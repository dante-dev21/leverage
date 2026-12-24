#include "PairField.h"
#include "BodySurface.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float FrameRates[] = {30.f, 60.f, 120.f};

	constexpr int32 Left = 0;

	/** Lets the tackler, a step away, take hold of the runner low down. His left hand finds a hip or a leg, because the runner's arm on that side is tucked around a ball. His right arm touches nothing, so that he holds on with a single hand. Then everything but the arm that holds is kept still, so that only the hold is tested. */
	void HoldOn(FPairField& Pair)
	{
		Pair.HandBall();
		for (const ESegment Part : {ForearmR, HandR})
		{
			Pair.Tackler->GetPart(Part)->SetCollisionResponseToAllChannels(ECR_Ignore);
		}
		Pair.Tackler->Intent.PadLevel = 1;
		Pair.Run(1);
		Pair.Tackler->Intent.bWrap = true;
		Pair.Run(1);
		// In a tackle a whole body hangs on the hand. A hand of less than a kilogram would shoot away as soon as it slips.
		Pair.Tackler->GetPart(HandL)->SetMassOverrideInKg(NAME_None, 40);
		Pair.Tackler->GetPart(HandL)->SetEnableGravity(false);
		// From here on only the hold keeps it where it is, not an edge that it bumps into.
		for (const ESegment Part : {ForearmL, HandL})
		{
			Pair.Tackler->GetPart(Part)->SetCollisionResponseToAllChannels(ECR_Ignore);
		}
		Pair.Runner->SetActorTickEnabled(false);
		for (int32 Part = 0; Part < Count; ++Part)
		{
			Pair.Runner->GetPart(static_cast<ESegment>(Part))->SetSimulatePhysics(false);
			if (Part != UpperArmL && Part != ForearmL && Part != HandL)
			{
				Pair.Tackler->GetPart(static_cast<ESegment>(Part))->SetSimulatePhysics(false);
			}
		}
		Pair.Run(0.5);
	}

	/** Pulls on the tackler's left hand for a frame. The faster the hand slides, the less it is pulled. */
	void PullHand(FPairField& Pair, const FVector& ForceN)
	{
		UPrimitiveComponent* Hand = Pair.Tackler->GetPart(HandL);
		Hand->AddForce((ForceN - 600 * Hand->GetPhysicsLinearVelocity() * SimUnits::MPerCm) * SimUnits::UEForcePerN);
		Pair.Run(1 / Pair.Rate);
	}

	/** Lets the tackler, who is held still by HoldOn, go down as far as his hand has come, as he does in a tackle. Or his arm would be too short to slide from a thigh to a shin. */
	void GoDownWithHand(FPairField& Pair, double Cm)
	{
		TArray<FVector> Places;
		for (int32 Part = 0; Part < Count; ++Part)
		{
			Places.Add(Pair.Tackler->GetPart(static_cast<ESegment>(Part))->GetComponentLocation() - FVector(0, 0, Cm));
		}
		for (int32 Part = 0; Part < Count; ++Part)
		{
			if (UPrimitiveComponent* Piece = Pair.Tackler->GetPart(static_cast<ESegment>(Part)); !Piece->IsSimulatingPhysics())
			{
				Piece->SetWorldLocation(Places[Part]);
			}
		}
	}

	/** The way down along the skin that the hand is on. */
	FVector DownTheSkin(const FPairField& Pair)
	{
		return FVector::VectorPlaneProject(FVector::DownVector, Pair.Tackler->HoldSpot(Left).GetUnitAxis(EAxis::X)).GetSafeNormal();
	}

	/** How hard the hand holds on along the skin, N. */
	double AlongTheSkin(const FPairField& Pair)
	{
		return FVector::VectorPlaneProject(Pair.Tackler->HoldForceN(Left), Pair.Tackler->HoldSpot(Left).GetUnitAxis(EAxis::X)).Size();
	}

	/** Where on the part it holds the hand has closed, cm. */
	FVector ClosedOn(const FPairField& Pair, int32 Held)
	{
		return Pair.Tackler->HoldSpot(Left).GetRelativeTransform(Pair.Runner->GetPart(static_cast<ESegment>(Held))->GetComponentTransform()).GetLocation();
	}

	/** Takes the strength out of every muscle for as long as it lives. */
	struct FNoMuscles
	{
		IConsoleVariable* Muscle = IConsoleManager::Get().FindConsoleVariable(TEXT("lev.Muscle"));
		const float Usual = Muscle->GetFloat();
		FNoMuscles() { Muscle->Set(0.f, ECVF_SetByConsole); }
		~FNoMuscles() { Muscle->Set(Usual, ECVF_SetByConsole); }
	};

	/** The tackler's left arm: all of him that moves in the tests that lay his hand somewhere. */
	constexpr ESegment MovingArm[] = {UpperArmL, ForearmL, HandL};

	/**
	 * Lays the tackler's left hand on one place of the runner, given in the space of that part, and lets it close there by itself.
	 * The runner stands like a statue, turned so that the place faces the tackler. Only the tackler's left arm moves. The rest of him is a
	 * statue too, let into the ground so that the arm reaches from the runner's hips down to his shins. Once the hand has closed it touches
	 * nothing any more, so that only the hold is tested. For the same reason the arm has to be limp: see FNoMuscles.
	 */
	bool LayHandOn(FPairField& Pair, ESegment Part, const FVector& SpotM)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			for (AAthlete* Each : {Pair.Runner, Pair.Tackler})
			{
				UPrimitiveComponent* Piece = Each->GetPart(static_cast<ESegment>(Index));
				Piece->SetSimulatePhysics(false);
				if (Piece != Pair.Runner->GetPart(Part) && Piece != Pair.Tackler->GetPart(HandL))
				{
					Piece->SetCollisionResponseToAllChannels(ECR_Ignore);
				}
			}
		}
		Pair.Runner->SetActorTickEnabled(false);
		const FTransform Held = Pair.Runner->GetPart(Part)->GetComponentTransform();
		const FVector Place = Held.TransformPositionNoScale(SpotM * SimUnits::CmPerM);
		const FVector Off = Held.TransformVectorNoScale(NearestSkin(Segments()[Part], SpotM).Normal);

		// A forearm's length in front of him, a little to the left.
		const FVector From = Pair.Tackler->GetPart(Pelvis)->GetComponentLocation();
		const FVector Move = FVector::VectorPlaneProject(Place - From, FVector::UpVector) - Pair.Direction(0) * 27 + Pair.Direction(90) * 10 + FVector::DownVector * 57;
		TArray<FVector> Places;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Places.Add(Pair.Tackler->GetPart(static_cast<ESegment>(Index))->GetComponentLocation() + Move);
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Pair.Tackler->GetPart(static_cast<ESegment>(Index))->SetWorldLocation(Places[Index], false, nullptr, ETeleportType::TeleportPhysics);
		}
		for (const ESegment Index : MovingArm)
		{
			Pair.Tackler->GetPart(Index)->SetSimulatePhysics(true);
		}
		UPrimitiveComponent* Hand = Pair.Tackler->GetPart(HandL);
		Hand->SetMassOverrideInKg(NAME_None, 40); // see HoldOn
		Hand->SetEnableGravity(false);

		// First in front of the place, then on to it.
		for (int32 Frame = 0; Frame < 2 * Pair.Rate && Pair.Tackler->HeldPart(Left) == INDEX_NONE; ++Frame)
		{
			Pair.Tackler->Intent.bWrap = Frame > 0.7 * Pair.Rate;
			const FVector Goal = Place + Off * (Pair.Tackler->Intent.bWrap ? -8 : 15); // a little behind the skin, to press the hand on it
			Hand->AddForce(((Goal - Hand->GetComponentLocation()) * SimUnits::MPerCm * 8000 - Hand->GetPhysicsLinearVelocity() * SimUnits::MPerCm * 1000) * SimUnits::UEForcePerN);
			Pair.Run(1 / Pair.Rate);
		}
		Hand->SetCollisionResponseToAllChannels(ECR_Ignore);
		Pair.Run(0.2);
		return Pair.Tackler->HeldPart(Left) == Part;
	}

	/** What became of a hand that was dragged along someone. */
	struct FDrag
	{
		TArray<int32> Over;     // the parts it held, one after the other
		double Down = 0;        // how far it came, m. Negative is up
		double Speed = 0;       // its fastest, m/s
		double Jump = 0;        // the furthest that the spot it holds moved in one frame, beyond what the hand itself moved, cm
		double Stretch = 0;     // the most the hold got longer in one frame, cm
		FString Way;
	};

	/** Drags the hand straight down, or up, at about a given speed, until it comes off or has stopped moving. */
	FDrag Drag(FPairField& Pair, const FVector& Way, double Mps)
	{
		FDrag Result;
		UPrimitiveComponent* Hand = Pair.Tackler->GetPart(HandL);
		const FVector Start = Hand->GetComponentLocation();
		FVector Spot = Pair.Tackler->HoldSpot(Left).GetLocation();
		FVector Before = Start;
		Result.Over.Add(Pair.Tackler->HeldPart(Left));
		for (int32 Frame = 0; Frame < 3 * Pair.Rate; ++Frame)
		{
			// What it takes to make the hand slip, and then what it takes to keep it moving.
			const double Hold = Pair.Tackler->HoldLimitN(Left) * (Pair.Tackler->IsSlipping(Left) ? 0.8 : 1.1);
			PullHand(Pair, Way * (Hold + 600 * Mps));
			const FVector Now = Hand->GetComponentLocation();
			Result.Speed = FMath::Max(Result.Speed, FVector::Dist(Now, Before) * SimUnits::MPerCm * Pair.Rate);
			if (Pair.Tackler->HeldPart(Left) == INDEX_NONE)
			{
				break;
			}
			const FVector Next = Pair.Tackler->HoldSpot(Left).GetLocation();
			Result.Jump = FMath::Max(Result.Jump, FVector::Dist(Next, Spot) - FVector::Dist(Now, Before));
			Result.Stretch = FMath::Max(Result.Stretch, FVector::Dist(Next, Now) - FVector::Dist(Spot, Before));
			Result.Over.AddUnique(Pair.Tackler->HeldPart(Left));
			Result.Down = (Start.Z - Now.Z) * SimUnits::MPerCm;
			Spot = Next;
			Before = Now;
		}
		for (const int32 Part : Result.Over)
		{
			Result.Way += FString::Printf(TEXT(" %s"), Part == INDEX_NONE ? TEXT("nothing") : Segments()[Part].Name);
		}
		Result.Way += Pair.Tackler->HeldPart(Left) == INDEX_NONE ? TEXT(", comes off") : TEXT(", still holds");
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripSlideTest, "Leverage.Arms.PulledHandSlidesAndResists", PhysicsTestFlags)
bool FGripSlideTest::RunTest(const FString&)
{
	for (const float Rate : FrameRates)
	{
		FPairField Pair(0.65, 40, Rate);
		HoldOn(Pair);

		// Down along his leg, harder and harder.
		const int32 First = Pair.Tackler->HeldPart(Left);
		TestTrue(TEXT("Holds a hip or a thigh"), First == Pelvis || First == ThighR);
		if (First == INDEX_NONE)
		{
			continue;
		}
		const double Start = Pair.Tackler->GetPart(HandL)->GetComponentLocation().Z;
		double Pull = 0, SlippedAt = 0, Hardest = 0, Resisted = 0, SlidS = 0, Lowest = Start;
		TArray<int32> Over = {First};
		while (Pair.Tackler->HeldPart(Left) != INDEX_NONE && Pull < 5000)
		{
			Pull += 300 / Rate;
			const double Before = Pair.Tackler->GetPart(HandL)->GetComponentLocation().Z;
			PullHand(Pair, DownTheSkin(Pair) * Pull);
			GoDownWithHand(Pair, Before - Pair.Tackler->GetPart(HandL)->GetComponentLocation().Z);
			if (Pair.Tackler->HeldPart(Left) == INDEX_NONE)
			{
				break;
			}
			const double Force = AlongTheSkin(Pair);
			Hardest = FMath::Max(Hardest, Force / Pair.Tackler->HoldLimitN(Left));
			if (Pair.Tackler->IsSlipping(Left))
			{
				SlippedAt = SlippedAt > 0 ? SlippedAt : Pull;
				Resisted += Force / Pair.Tackler->HoldLimitN(Left) / Rate;
				SlidS += 1 / Rate;
				Lowest = Pair.Tackler->GetPart(HandL)->GetComponentLocation().Z;
			}
			Over.AddUnique(Pair.Tackler->HeldPart(Left));
		}
		FString Way;
		for (const int32 Part : Over)
		{
			Way += FString::Printf(TEXT(" %s"), Segments()[Part].Name);
		}
		const FVector Shoulder = Pair.Tackler->GetPart(Chest)->GetComponentTransform().TransformPositionNoScale((Segments()[UpperArmL].Joint - Segments()[Chest].Centre) * SimUnits::CmPerM);
		const FVector HandAt = Pair.Tackler->GetPart(HandL)->GetComponentLocation();
		AddInfo(FString::Printf(TEXT("%.0f fps: at the end the hand is %.1f cm from the shoulder, at a height of %.0f cm. A straight arm is %.0f cm long. The hand began at a height of %.0f cm and ends at %.0f cm. The shin begins at %.0f cm"), Rate, FVector::Dist(Shoulder, HandAt), Shoulder.Z, 100 * (Segments()[UpperArmL].Joint.Z - Segments()[HandL].Centre.Z), Start, Lowest, Pair.Runner->GetPart(ShankR)->GetComponentTransform().TransformPositionNoScale(FVector(0, 0, 22)).Z));
		AddInfo(FString::Printf(TEXT("%.0f fps: slips from %.0f N on, slides down %.0f cm in %.1f s over%s, holding %.0f%% of its limit meanwhile and never more than %.0f%%, comes off at %.0f N"), Rate, SlippedAt, Start - Lowest, SlidS, *Way, 100 * Resisted / FMath::Max(SlidS, 0.001), 100 * Hardest, Pull));
		TestTrue(TEXT("It slides instead of letting go at once"), Start - Lowest > 15);
		TestTrue(TEXT("on to the next part"), Over.Num() > 1);
		const double Share = Resisted / FMath::Max(SlidS, 0.001);
		TestTrue(TEXT("and goes on resisting"), Share > 0.6);
		TestTrue(TEXT("but with no more than it can hold"), Share < 1.15);
		// The solver limits the two directions along the skin one by one, so for a moment they can add up to more.
		TestTrue(TEXT("and never far above that"), Hardest < 1.45);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripRimTest, "Leverage.Arms.HandSlidesPastTheRims", PhysicsTestFlags)
bool FGripRimTest::RunTest(const FString&)
{
	struct FFrom { const TCHAR* Name; float Turn; FVector Spot; };
	const FNoMuscles Limp;
	// On the hips, a leg below each of them.
	const FFrom Sides[] = {
		{TEXT("front"), 0, FVector(0.1, 0.1, 0.03)},
		{TEXT("back"), 180, FVector(-0.1, 0.1, 0.03)},
		{TEXT("side"), 90, FVector(0, -0.16, 0.03)},
	};
	for (const float Rate : FrameRates)
	{
		for (const FFrom& Side : Sides)
		{
			for (const double Mps : {0.3, 1.0, 2.0})
			{
				FPairField Pair(0.65, 40, Rate, Side.Turn);
				const FString What = FString::Printf(TEXT("%.0f fps, from the %s of the hips at %.1f m/s"), Rate, Side.Name, Mps);
				if (!TestTrue(What + TEXT(": the hand closes on the hips"), LayHandOn(Pair, Pelvis, Side.Spot)))
				{
					continue;
				}
				const FDrag Slide = Drag(Pair, FVector::DownVector, Mps);
				AddInfo(FString::Printf(TEXT("%s: slides %.0f cm down over%s. At most %.1f m/s, the spot jumps %.1f cm, the hold gets %.1f cm longer in a frame"), *What, Slide.Down * 100, *Slide.Way, Slide.Speed, Slide.Jump, Slide.Stretch));
				TestTrue(What + TEXT(": past the rim of the hips, on to the thigh"), Slide.Over.Contains(ThighL) || Slide.Over.Contains(ThighR));
				TestTrue(What + TEXT(": past the rim of the thigh, on to the shin"), Slide.Over.Contains(ShankL) || Slide.Over.Contains(ShankR));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripJumpTest, "Leverage.Arms.HoldNeverJumps", PhysicsTestFlags)
bool FGripJumpTest::RunTest(const FString&)
{
	const FNoMuscles Limp;
	// Up the inner side of a thigh there is no skin to go on to. The hips are wider all round, so the nearest skin is far away, in front or behind.
	for (const float Rate : FrameRates)
	{
		for (const double Ahead : {0.0, 0.02, -0.02})
		{
			for (const double Mps : {0.3, 1.0, 2.0})
			{
				FPairField Pair(0.65, 40, Rate, 90);
				const FString What = FString::Printf(TEXT("%.0f fps, up the inner thigh %.0f cm ahead of the middle at %.1f m/s"), Rate, Ahead * 100, Mps);
				if (!TestTrue(What + TEXT(": the hand closes on the thigh"), LayHandOn(Pair, ThighR, FVector(Ahead, -FMath::Sqrt(FMath::Square(0.075) - Ahead * Ahead), 0.05))))
				{
					continue;
				}
				const FDrag Slide = Drag(Pair, FVector::UpVector, Mps);
				AddInfo(FString::Printf(TEXT("%s: slides %.0f cm up over%s. At most %.1f m/s, the spot jumps %.1f cm, the hold gets %.1f cm longer in a frame"), *What, -Slide.Down * 100, *Slide.Way, Slide.Speed, Slide.Jump, Slide.Stretch));
				TestTrue(What + TEXT(": it slides"), -Slide.Down > 0.05);
				TestTrue(What + TEXT(": the hold never jumps to skin that is far away"), Slide.Jump < 5);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripOffTest, "Leverage.Arms.PulledStraightOffLetsGo", PhysicsTestFlags)
bool FGripOffTest::RunTest(const FString&)
{
	for (const float Rate : FrameRates)
	{
		FPairField Pair(0.65, 40, Rate);
		HoldOn(Pair);
		const int32 Held = Pair.Tackler->HeldPart(Left);
		TestTrue(TEXT("Holds a hip or a thigh"), Held == Pelvis || Held == ThighR);
		if (Held == INDEX_NONE)
		{
			continue;
		}
		const double Limit = Pair.Tackler->HoldLimitN(Left);
		const FVector Before = ClosedOn(Pair, Held);
		FVector After = Before;
		double Pull = 0;
		while (Pair.Tackler->HeldPart(Left) == Held && Pull < 5000)
		{
			Pull += 300 / Rate;
			After = ClosedOn(Pair, Held);
			PullHand(Pair, Pair.Tackler->HoldSpot(Left).GetUnitAxis(EAxis::X) * Pull);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: a hand that can hold %.0f N comes straight off the %s at %.0f N, after slipping %.1f cm"), Rate, Limit, Segments()[Held].Name, Pull, FVector::Dist(Before, After)));
		TestEqual(TEXT("Comes off"), Pair.Tackler->HeldPart(Left), static_cast<int32>(INDEX_NONE));
		TestTrue(TEXT("without sliding far"), FVector::Dist(Before, After) < 8);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripCreepTest, "Leverage.Arms.FirmHoldDoesNotCreep", PhysicsTestFlags)
bool FGripCreepTest::RunTest(const FString&)
{
	for (const float Rate : FrameRates)
	{
		FPairField Pair(0.65, 40, Rate);
		HoldOn(Pair);
		const int32 Held = Pair.Tackler->HeldPart(Left);
		TestTrue(TEXT("Holds a hip or a thigh"), Held == Pelvis || Held == ThighR);
		if (Held == INDEX_NONE)
		{
			continue;
		}
		// Just under the limit, for a long time.
		double Pull = 0;
		auto Lean = [&]
		{
			Pull = FMath::Max(0.0, Pull + (0.9 * Pair.Tackler->HoldLimitN(Left) - AlongTheSkin(Pair)) * 2 / Rate);
			PullHand(Pair, DownTheSkin(Pair) * Pull);
		};
		for (int32 Frame = 0; Frame < 2 * Rate; ++Frame)
		{
			Lean();
		}
		const FVector Before = ClosedOn(Pair, Held);
		double Force = 0;
		bool bSlipped = false;
		for (int32 Frame = 0; Frame < 4 * Rate; ++Frame)
		{
			Lean();
			Force += AlongTheSkin(Pair) / (4 * Rate);
			bSlipped |= Pair.Tackler->IsSlipping(Left);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: pulled with %.0f of %.0f N for 4 s, the hold moved %.2f cm"), Rate, Force, Pair.Tackler->HoldLimitN(Left), FVector::Dist(Before, ClosedOn(Pair, Held))));
		TestEqual(TEXT("Still holds the same part"), Pair.Tackler->HeldPart(Left), Held);
		TestFalse(TEXT("Never slipped"), bSlipped);
		TestTrue(TEXT("Did not creep"), FVector::Dist(Before, ClosedOn(Pair, Held)) < 0.1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripDragTest, "Leverage.Arms.TacklerAroundTheLegsOutlastsAHandOnTheChest", PhysicsTestFlags)
bool FGripDragTest::RunTest(const FString&)
{
	constexpr double HarderN = 600; // each second
	// Two bodies that fall over each other never do it the same way twice, so this compares the sum of several tries.
	double Sum[2] = {0, 0};
	for (const float Rate : FrameRates)
	{
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const bool bLegs = Try % 2 == 1;
			double Held = 0;
			FPairField Pair(0.65, 40 + 90 * (Try / 2), Rate);
			AFootball* Busy = nullptr;
			if (bLegs)
			{
				Pair.Tackler->Intent.PadLevel = 1;
			}
			else
			{
				// One arm is busy with a ball. The other hand is laid on the chest.
				Busy = Pair.Field.World->SpawnActor<AFootball>(Pair.Tackler->GetActorLocation() - Pair.Tackler->GetActorRightVector() * 60, FRotator::ZeroRotator);
				Pair.Tackler->TakeBall(Busy);
			}
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			for (int32 Frame = 0; Frame < Rate; ++Frame)
			{
				if (!bLegs && Pair.Tackler->HeldPart(1) != Chest)
				{
					UPrimitiveComponent* Hand = Pair.Tackler->GetPart(HandR);
					const FVector To = Pair.Runner->GetPart(Chest)->GetComponentLocation() - Hand->GetComponentLocation();
					Hand->AddForce(To.GetSafeNormal() * 400 * SimUnits::UEForcePerN);
				}
				Pair.Run(1 / Rate);
			}
			const int32 First = Pair.Tackler->HeldPart(1);
			while (Pair.Tackler->IsWrapping() && Held < 6)
			{
				Pair.Runner->GetPart(Pelvis)->AddForce(Pair.Direction(0) * HarderN * Held * SimUnits::UEForcePerN);
				Pair.Run(1 / Rate);
				Held += 1 / Rate;
			}
			AddInfo(FString::Printf(TEXT("%.0f fps, dragged away with %.0f N more each second: %s stays on for %.2f s"), Rate, HarderN, bLegs ? TEXT("a tackler around the legs") : *FString::Printf(TEXT("a hand on the %s"), First == INDEX_NONE ? TEXT("nothing") : Segments()[First].Name), Held));
			TestEqual(TEXT("Has hold of what it should"), First == Chest, !bLegs);
			Sum[bLegs] += Held;
		}
	}
	TestTrue(TEXT("The one around the legs stays on longer"), Sum[1] > Sum[0] * 1.2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadsTest, "Leverage.Arms.PadsSpreadAHit", PhysicsTestFlags)
bool FPadsTest::RunTest(const FString&)
{
	// One frame for each physics step, to see the whole blow.
	FPairField Pair(1.1, 40, 240);
	Pair.Run(1);
	const FVector Way = Pair.Direction(0);
	auto Speed = [&Pair, Way] { return FVector::DotProduct(Pair.Runner->CentreOfMassVelocity(), Way) * SimUnits::MPerCm; };
	auto Apart = [&Pair, Way] { return FVector::DotProduct(Pair.Runner->GetPart(Chest)->GetComponentLocation() - Pair.Tackler->GetPart(Chest)->GetComponentLocation(), Way) * SimUnits::MPerCm; };
	Pair.Tackler->Shove(Way, 400);
	TArray<double> Force;
	double Before = Speed(), Nearest = Apart(), Peak = 0;
	Pair.Run(0.6, [&]
	{
		const double Now = Speed();
		Force.Add((Now - Before) * Pair.Rate * Pair.Runner->MassKg);
		Before = Now;
		Peak = FMath::Max(Peak, Force.Last());
		Nearest = FMath::Min(Nearest, Apart());
	});
	// How long he is pushed with at least a fifth of the greatest force, without a break.
	int32 Steps = 0, Longest = 0;
	for (const double Each : Force)
	{
		Steps = Each > Peak * 0.2 ? Steps + 1 : 0;
		Longest = FMath::Max(Longest, Steps);
	}
	AddInfo(FString::Printf(TEXT("Hit at 4 m/s: at most %.1f kN, a blow of %.0f ms, chests never nearer than %.0f cm"), Peak / 1000, Longest * 1000 / Pair.Rate, Nearest * 100));
	TestTrue(TEXT("The blow takes tens of milliseconds"), Longest * 1000 / Pair.Rate > 20);
	TestTrue(TEXT("They do hit each other"), Peak > 2000);
	TestTrue(TEXT("and do not sink into each other"), Nearest > 0.2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadsHardTest, "Leverage.Arms.HardHitsDoNotGoThrough", PhysicsTestFlags)
bool FPadsHardTest::RunTest(const FString&)
{
	// How far two parts are inside each other, cm.
	auto Overlap = [](const AAthlete& One, const AAthlete& Other, ESegment Mine, ESegment Theirs)
	{
		const FSegmentPlan& Plan = Segments()[Mine];
		const FVector Half = Plan.Size * 0.5 * SimUnits::CmPerM;
		const FCollisionShape Shape = Plan.bBox ? FCollisionShape::MakeBox(Half) : FCollisionShape::MakeCapsule(Half.X, Half.Z);
		const UPrimitiveComponent* Part = One.GetPart(Mine);
		FMTDResult Out;
		return Other.GetPart(Theirs)->ComputePenetration(Out, Shape, Part->GetComponentLocation(), Part->GetComponentQuat()) ? static_cast<double>(Out.Distance) : 0.0;
	};
	for (const float Rate : FrameRates)
	{
		for (const double Mps : {10.0, 11.0, 12.0})
		{
			double Deepest = 0, DeepestOfAll = 0, Lost = 0;
			int32 Through = 0, Missed = 0;
			FString Which;
			constexpr int32 Moments = 5;
			for (int32 Moment = 0; Moment < Moments; ++Moment)
			{
				// Two who run at each other close in by up to 5 cm in one physics step, so these meet at different moments of it.
				FPairField Pair(1.1 + 0.05 * Moment / Moments, 40, Rate);
				for (TActorIterator<AStaticMeshActor> Floor(Pair.Field.World); Floor; ++Floor)
				{
					Floor->Destroy(); // in the air nothing else can push them, so together they have to keep their momentum
				}
				const FVector Way = Pair.Direction(0);
				for (int32 Index = 0; Index < Count; ++Index)
				{
					const ESegment Part = static_cast<ESegment>(Index);
					Pair.Tackler->GetPart(Part)->AddImpulse(Way * Mps / 2 * SimUnits::CmPerM * Pair.Tackler->GetPart(Part)->GetMass());
					Pair.Runner->GetPart(Part)->AddImpulse(-Way * Mps / 2 * SimUnits::CmPerM * Pair.Runner->GetPart(Part)->GetMass());
				}
				double Nearest = UE_BIG_NUMBER, Deep = 0;
				Pair.Run(0.3, [&]
				{
					Nearest = FMath::Min(Nearest, FVector::DotProduct(Pair.Runner->GetPart(Chest)->GetComponentLocation() - Pair.Tackler->GetPart(Chest)->GetComponentLocation(), Way));
					Deep = FMath::Max(Deep, Overlap(*Pair.Tackler, *Pair.Runner, Chest, Chest));
					for (const ESegment Mine : {Pelvis, Abdomen, Chest, Head, ThighL, ThighR, ShankL, ShankR})
					{
						for (const ESegment Theirs : {Pelvis, Abdomen, Chest, Head, ThighL, ThighR, ShankL, ShankR})
						{
							const double Each = Overlap(*Pair.Tackler, *Pair.Runner, Mine, Theirs);
							if (Each > DeepestOfAll)
							{
								DeepestOfAll = Each;
								Which = FString::Printf(TEXT("%s in %s"), Segments()[Mine].Name, Segments()[Theirs].Name);
							}
						}
					}
				});
				Through += Nearest < 0;
				Missed += Nearest > 30;
				Deepest = FMath::Max(Deepest, Deep);
				const FVector Kept = (Pair.Tackler->CentreOfMassVelocity() * Pair.Tackler->MassKg + Pair.Runner->CentreOfMassVelocity() * Pair.Runner->MassKg) * SimUnits::MPerCm;
				Lost = FMath::Max(Lost, FVector::VectorPlaneProject(Kept, FVector::UpVector).Size());
			}
			AddInfo(FString::Printf(TEXT("%.0f fps, head on at %.0f m/s, %d moments of first touch: chests go through each other in %d, at most %.1f cm deep, any two padded parts at most %.1f cm (%s). Momentum that came from nowhere: at most %.1f of %.0f Ns"), Rate, Mps, Moments, Through, Deepest, DeepestOfAll, *Which, Lost, Mps / 2 * 100));
			TestEqual(TEXT("The chests meet every time"), Missed, 0);
			TestEqual(TEXT("They never go through each other"), Through, 0);
			TestTrue(TEXT("The give stays about within 5 cm"), Deepest < 6);
			TestTrue(TEXT("and that of every other part too"), DeepestOfAll < 6);
			TestTrue(TEXT("Together they keep their momentum"), Lost < Mps / 2 * 100 * 0.02);
		}
	}
	return true;
}

#endif
