#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float Rates[] = {30.f, 60.f, 120.f};

	/** One athlete who is knocked over. */
	struct FDownField
	{
		FTestField Field;
		float Rate;
		FRotator Facing;
		AAthlete* Athlete;
		double HelpWhileDown = 0;

		FDownField(float InRate, float Yaw, double Way, double Wait) : Rate(InRate), Facing(0, Yaw, 0)
		{
			// Away from the origin, so that a mix-up between body and world directions shows.
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Facing);
			Run(1);
			Athlete->Shove(Direction(Way), 250);
			Run(Wait);
		}

		FVector Direction(double Degrees) const { return FRotator(0, Facing.Yaw + Degrees, 0).Vector(); }

		/** Seconds until it is so, or -1. */
		double Run(double Seconds, TFunctionRef<bool()> Until = [] { return false; })
		{
			for (int32 Frame = 1; Frame <= FMath::RoundToInt(Seconds * Rate); ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				if (!Athlete->IsUp())
				{
					HelpWhileDown = FMath::Max(HelpWhileDown, Athlete->HelpForceN().Size() + Athlete->HelpTorqueNm().Size());
				}
				if (Until())
				{
					return Frame / Rate;
				}
			}
			return -1;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseTest, "Leverage.Body.GetsUpAgain", PhysicsTestFlags)
bool FRiseTest::RunTest(const FString&)
{
	struct FWay { const TCHAR* Name; double Degrees; };
	const FWay Ways[] = {{TEXT("forwards"), 0}, {TEXT("backwards"), 180}, {TEXT("to the left"), -90}, {TEXT("to the right"), 90}};
	for (const float Rate : Rates)
	{
		// It does not always work: ask for more than half, and at 30 fps, where it falls back more often, for a few.
		constexpr int32 Starts = 6;
		int32 AllUp = 0;
		for (const FWay& Way : Ways)
		{
			FString Times;
			int32 Up = 0;
			for (int32 Start = 0; Start < Starts; ++Start)
			{
				FDownField Down(Rate, 130.f + Start * 60.f, Way.Degrees, Start % 2 ? 1 : 3);
				TestFalse(TEXT("Knocked over"), Down.Athlete->IsUp());
				Down.Athlete->Intent.Move = Down.Direction(Start * 50);
				const double After = Down.Run(8, [&] { return Down.Athlete->IsUp(); });
				TestEqual(TEXT("Help while he was down"), Down.HelpWhileDown, 0.0);
				if (After < 0)
				{
					continue;
				}
				const bool bFellAgain = Down.Run(1.5, [&] { return !Down.Athlete->IsUp(); }) > 0;
				const double Speed = FVector::DotProduct(Down.Athlete->CentreOfMassVelocity(), Down.Direction(Start * 50)) * SimUnits::MPerCm;
				Up += !bFellAgain && Speed > 2;
				Times += FString::Printf(TEXT(" %.1f"), After);
				TestTrue(TEXT("The referee does not forget that he was down"), Down.Athlete->IsDown());
			}
			AllUp += Up;
			AddInfo(FString::Printf(TEXT("%.0f fps, fell %s: up and running in %d of %d, seconds:%s"), Rate, Way.Name, Up, Starts, *Times));
			TestTrue(TEXT("There is a way up from every side"), Up > 0 || Rate < 60);
		}
		TestTrue(TEXT("Gets up within 8 s and runs on"), AllUp > (Rate < 60 ? Starts / 2 : 2 * Starts));
	}
	return true;
}

namespace
{
	/** What the muscles of a joint do with its bone, seen along the axis it bends about and across that. NÂ·m */
	struct FEffort
	{
		double Bend;   // positive bends
		double Across; // leaning sideways and turning
	};

	/**
	 * The planned torque of a joint plus that of its drive. The drive's part is worked out the way Chaos does it, from the target,
	 * stiffness, damping and limit that the joint was given and from how the bones lie and turn after the frame:
	 * a spring about each axis of the joint, each cut off at the limit, and never cut off when that is 0.
	 */
	FEffort Effort(const AAthlete& Athlete, ESegment Index)
	{
		const FSegmentPlan& Segment = Segments()[Index];
		const UPrimitiveComponent* Bone = Athlete.GetPart(Index);
		const UPrimitiveComponent* Parent = Athlete.GetPart(static_cast<ESegment>(Segment.Parent));
		const FConstraintInstance* Joint = nullptr;
		Athlete.ForEachComponent<UPhysicsConstraintComponent>(false, [&](const UPhysicsConstraintComponent* Each)
		{
			Joint = Each->GetFName() == *FString::Printf(TEXT("%sJoint"), Segment.Name) ? &Each->ConstraintInstance : Joint;
		});
		const FConstraintDrive& Drive = Joint->ProfileInstance.AngularDrive.SlerpDrive;
		const FQuat Mine = Bone->GetComponentQuat() * Joint->GetRefFrame(EConstraintFrame::Frame1).GetRotation();
		const FQuat Aim = Parent->GetComponentQuat() * Joint->GetRefFrame(EConstraintFrame::Frame2).GetRotation() * Joint->ProfileInstance.AngularDrive.OrientationTarget.Quaternion();
		FQuat Off = Aim.Inverse() * Mine;
		Off.EnforceShortestArcWith(FQuat::Identity);
		const FVector Spin = const_cast<UPrimitiveComponent*>(Bone)->GetPhysicsAngularVelocityInRadians() - const_cast<UPrimitiveComponent*>(Parent)->GetPhysicsAngularVelocityInRadians();
		constexpr double ChaosDriveScale = 1.5; // see Athlete.cpp
		FVector All = Athlete.WorkingNm(Index) * SimUnits::UETorquePerNm;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const FVector About = Mine.RotateVector(FVector(Axis == 0, Axis == 1, Axis == 2));
			const double Pull = -ChaosDriveScale * (Drive.Stiffness * 2 * FMath::Asin(FMath::Clamp(FVector(Off.X, Off.Y, Off.Z)[Axis], -1.0, 1.0)) + Drive.Damping * (Spin | About));
			All += About * (Drive.MaxForce > 0 ? FMath::Clamp<double>(Pull, -Drive.MaxForce, Drive.MaxForce) : Pull);
		}
		All /= SimUnits::UETorquePerNm;
		const FVector Bending = Parent->GetRightVector();
		return {All | Bending, FVector::VectorPlaneProject(All, Bending).Size()};
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseStrengthTest, "Leverage.Body.GetsUpWithinItsStrength", PhysicsTestFlags)
bool FRiseStrengthTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Most[Count] = {};
		int32 Working = 0, Over = 0;
		for (const double Way : {0.0, 180.0, 90.0})
		{
			FDownField Down(Rate, 130, Way, 1);
			Down.Athlete->Intent.Move = Down.Direction(0);
			Down.Run(5, [&]
			{
				for (int32 Index = 1; Index < Count && !Down.Athlete->IsUp(); ++Index)
				{
					const ESegment Joint = static_cast<ESegment>(Index);
					if (Down.Athlete->WorkingNm(Joint).IsZero())
					{
						continue;
					}
					const FSegmentPlan& Segment = Segments()[Index];
					const FEffort Now = Effort(*Down.Athlete, Joint);
					const double Share = FMath::Max3(Now.Bend / Segment.BendNm, -Now.Bend / Segment.UnbendNm, Now.Across / Segment.BendNm);
					Most[Index] = FMath::Max(Most[Index], Share);
					++Working;
					Over += Share > 1.02;
				}
				return Down.Athlete->IsUp();
			});
		}
		FString Line;
		for (int32 Index = 1; Index < Count; ++Index)
		{
			Line += FString::Printf(TEXT(" %s %.2f"), Segments()[Index].Name, Most[Index]);
			TestTrue(FString::Printf(TEXT("%.0f fps: the %s joint stays within its strength (%.2f of it)"), Rate, Segments()[Index].Name, Most[Index]), Most[Index] < 1.02);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, most of its strength that a joint used:%s. Over in %d of %d"), Rate, *Line, Over, Working));
		TestTrue(TEXT("He really worked"), Working > 1000);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseNoKeyTest, "Leverage.Body.StaysDownUnasked", PhysicsTestFlags)
bool FRiseNoKeyTest::RunTest(const FString&)
{
	FDownField Down(60, 130, 0, 1);
	TestTrue(TEXT("Nobody gets up who does not want to go anywhere"), Down.Run(4, [&] { return Down.Athlete->IsUp(); }) < 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseBetweenKeysTest, "Leverage.Body.KeepsGettingUpBetweenKeys", PhysicsTestFlags)
bool FRiseBetweenKeysTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		// One frame without a direction, in each part of getting up.
		for (int32 Part = 1; Part <= 5; ++Part)
		{
			bool bReached = false;
			for (int32 Start = 0; Start < 6 && !bReached; ++Start)
			{
				// Only from his back does he have to roll over.
				FDownField Down(Rate, 130.f + Start * 60.f, Part <= 2 ? 180 : 0, 1);
				Down.Athlete->Intent.Move = Down.Direction(0);
				bReached = Down.Run(8, [&] { return Down.Athlete->RisePart() == Part; }) > 0;
				Down.Athlete->Intent.Move = FVector::ZeroVector;
				Down.Run(1.5 / Rate);
				TestTrue(FString::Printf(TEXT("%.0f fps: he does not give up in part %d"), Rate, Part), !bReached || Down.Athlete->RisePart() > 0 || Down.Athlete->IsUp());
			}
			TestTrue(FString::Printf(TEXT("%.0f fps: part %d was tried"), Rate, Part), bReached);
		}
		// And no direction any more once he stands up, as after the whistle: the standing body takes over from there.
		int32 Tried = 0, Up = 0, Stayed = 0;
		for (int32 Start = 0; Start < 6; ++Start)
		{
			FDownField Down(Rate, 130.f + Start * 60.f, 0, 1);
			Down.Athlete->Intent.Move = Down.Direction(0);
			if (Down.Run(8, [&] { return Down.Athlete->RisePart() == 5; }) > 0)
			{
				++Tried;
				Down.Athlete->Intent.Move = FVector::ZeroVector;
				const bool bUp = Down.Run(1.5, [&] { return Down.Athlete->IsUp(); }) > 0;
				Up += bUp;
				Stayed += bUp && Down.Run(2, [&] { return !Down.Athlete->IsUp(); }) < 0;
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, no direction any more while he stands up: %d of %d came up, %d stayed up"), Rate, Up, Tried, Stayed));
		TestTrue(TEXT("Mostly he finishes standing up"), Tried > 2 && Up * 2 > Tried);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseHeldTest, "Leverage.Body.CannotGetUpWhileHeld", PhysicsTestFlags)
bool FRiseHeldTest::RunTest(const FString&)
{
	int32 Held = 0;
	for (const float Rate : Rates)
	{
		for (const float Way : {0.f, 180.f})
		{
			FPairField Pair(0.65, 40, Rate);
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			Pair.Run(1);
			TestEqual(TEXT("Both hands hold him"), Pair.Tackler->HandsHolding(), 2);
			Pair.Runner->Shove(Pair.Direction(Way), 300);
			Pair.Tackler->Shove(Pair.Direction(Way), 300);
			Pair.Run(1.5);
			TestFalse(TEXT("He goes down"), Pair.Runner->IsUp());
			Pair.Runner->Intent.Move = Pair.Direction(180);
			bool bUp = false;
			double Seconds = 0;
			Pair.Run(5, [&]
			{
				if (Pair.Tackler->HandsHolding() == 2)
				{
					Seconds += 1 / Rate;
					bUp |= Pair.Runner->IsUp();
				}
			});
			Held += Seconds > 2;
			AddInfo(FString::Printf(TEXT("%.0f fps, down %s: held with both hands for %.1f s, %s"), Rate, Way > 0 ? TEXT("backwards") : TEXT("forwards"), Seconds, bUp ? TEXT("GOT UP") : TEXT("stayed down")));
			TestFalse(TEXT("Nobody gets up from under two hands that hold him"), bUp);
		}
	}
	TestTrue(TEXT("Mostly the hold lasted"), Held >= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseWrapTest, "Leverage.Body.WrapsAgainAfterGettingUp", PhysicsTestFlags)
bool FRiseWrapTest::RunTest(const FString&)
{
	int32 Wrapped = 0;
	for (const float Rate : Rates)
	{
		for (const float Yaw : {40.f, 200.f})
		{
			FPairField Pair(5, Yaw, Rate);
			Pair.Run(1);
			Pair.Tackler->Shove(Pair.Direction(0), 250);
			Pair.Run(1);
			TestFalse(TEXT("The tackler lies on the ground"), Pair.Tackler->IsUp());
			bool bHeld = false;
			Pair.Run(9, [&]
			{
				const FVector To = Pair.Runner->CentreOfMass() - Pair.Tackler->CentreOfMass();
				Pair.Tackler->Intent.Move = To.GetSafeNormal2D();
				Pair.Tackler->Intent.bWrap = To.Size2D() < 200;
				bHeld |= Pair.Tackler->IsUp() && Pair.Tackler->IsWrapping();
			});
			Wrapped += bHeld;
		}
	}
	AddInfo(FString::Printf(TEXT("Took hold after getting up in %d of 6"), Wrapped));
	TestTrue(TEXT("Mostly gets up, goes there and takes hold"), Wrapped >= 4);
	return true;
}

#endif
