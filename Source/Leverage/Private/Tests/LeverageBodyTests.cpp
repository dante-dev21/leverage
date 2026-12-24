#include "Athlete.h"
#include "TestField.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	AAthlete* StandAthlete(FTestField& Field)
	{
		return Field.World->SpawnActor<AAthlete>(FVector(0, 0, 102.5), FRotator::ZeroRotator);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyStandsTest, "Leverage.Body.StandsOnItsOwnLegs", PhysicsTestFlags)
bool FBodyStandsTest::RunTest(const FString&)
{
	FTestField Field;
	AAthlete* Athlete = StandAthlete(Field);
	double Mass = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Mass += Athlete->GetPart(static_cast<ESegment>(Index))->GetMass();
	}
	TestNearlyEqual(TEXT("Parts add up to body mass"), Mass, 100.0, 0.5);
	const double StartHeight = Athlete->CentreOfMass().Z;
	Field.Step(2); // weight starts over the ankles and settles over the middle of the feet
	const FVector Settled = Athlete->CentreOfMass();
	double Sway = 0;
	Field.Step(5, [&] { Sway = FMath::Max(Sway, FVector::Dist2D(Settled, Athlete->CentreOfMass())); });
	const double Height = Athlete->CentreOfMass().Z;
	AddInfo(FString::Printf(TEXT("Centre of mass %.1f cm high (started %.1f), swayed %.2f cm in 5 s, weight %.1f cm from the middle of the feet"), Height, StartHeight, Sway, Athlete->BalanceError().Size() * 100));
	TestTrue(TEXT("Still standing"), Athlete->IsUp() && Height > StartHeight - 6);
	TestEqual(TEXT("Has no need to step"), Athlete->StepsTaken(), 0);
	TestTrue(TEXT("Stands quietly"), Sway < 2);
	TestTrue(TEXT("Weight is over the middle of the feet"), Athlete->BalanceError().Size() < 0.04);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyShoveTest, "Leverage.Body.ShoveDecidesFall", PhysicsTestFlags)
bool FBodyShoveTest::RunTest(const FString&)
{
	double FeetMoved = 0;
	int32 Steps = 0;
	auto Shove = [this, &FeetMoved, &Steps](float ImpulseNs, float Yaw)
	{
		FTestField Field;
		AAthlete* Athlete = StandAthlete(Field);
		Field.Step(1.5f);
		const FVector Feet[2] = {Athlete->GetPart(FootL)->GetComponentLocation(), Athlete->GetPart(FootR)->GetComponentLocation()};
		Athlete->Shove(FRotator(0, Yaw, 0).Vector(), ImpulseNs);
		double Worst = 0;
		Field.Step(4, [&] { Worst = FMath::Max(Worst, Athlete->BalanceError().Size()); });
		const double Height = Athlete->CentreOfMass().Z;
		AddInfo(FString::Printf(TEXT("%.0f Ns at %.0f deg: %s, balance off by up to %.0f cm, ends %.0f cm high"), ImpulseNs, Yaw, Athlete->IsUp() ? TEXT("stayed up") : TEXT("fell"), Worst * 100, Height));
		Steps = Athlete->StepsTaken();
		FeetMoved = 0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FeetMoved = FMath::Max(FeetMoved, FVector::Dist2D(Feet[Side], Athlete->GetPart(Side ? FootR : FootL)->GetComponentLocation()));
		}
		return Height;
	};
	for (const float Yaw : {0.f, 90.f, 180.f, 270.f})
	{
		TestTrue(TEXT("Rides out a light shove"), Shove(20, Yaw) > 90);
		TestTrue(FString::Printf(TEXT("without moving its feet (%.0f cm)"), FeetMoved), FeetMoved < 10);
		TestEqual(TEXT("or taking a step"), Steps, 0);
		TestTrue(TEXT("Goes down from a hard shove"), Shove(200, Yaw) < 50);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyStepTest, "Leverage.Body.StepsCatchShove", PhysicsTestFlags)
bool FBodyStepTest::RunTest(const FString&)
{
	auto Catch = [this](float ImpulseNs, float Yaw, float FramesPerSecond)
	{
		FTestField Field;
		AAthlete* Athlete = StandAthlete(Field);
		Field.Step(1.5f);
		Athlete->Shove(FRotator(0, Yaw, 0).Vector(), ImpulseNs);
		for (int32 Frame = 0; Frame < 4 * FramesPerSecond; ++Frame)
		{
			Field.World->Tick(LEVELTICK_All, 1.f / FramesPerSecond);
			++GFrameCounter;
		}
		const FString What = FString::Printf(TEXT("%.0f Ns at %.0f deg, %.0f fps"), ImpulseNs, Yaw, FramesPerSecond);
		AddInfo(FString::Printf(TEXT("%s: %s after %d steps"), *What, Athlete->IsUp() ? TEXT("stayed up") : TEXT("fell"), Athlete->StepsTaken()));
		TestTrue(What + TEXT(" stays up"), Athlete->IsUp() && Athlete->CentreOfMass().Z > 80);
		TestTrue(What + TEXT(" needs a step"), Athlete->StepsTaken() > 0);
	};
	for (const float Yaw : {0.f, 90.f, 180.f, 270.f})
	{
		Catch(50, Yaw, 60);
		Catch(75, Yaw, 60);
		Catch(60, Yaw, 30);
		Catch(60, Yaw, 120);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyGatherTest, "Leverage.Body.FeetComeBackTogether", PhysicsTestFlags)
bool FBodyGatherTest::RunTest(const FString&)
{
	for (const float Yaw : {90.f, 270.f})
	{
		FTestField Field;
		AAthlete* Athlete = StandAthlete(Field);
		Field.Step(1.5f);
		Athlete->Shove(FRotator(0, Yaw, 0).Vector(), 60);
		double Widest = 0;
		auto Stance = [&] { return Athlete->GetPart(FootR)->GetComponentLocation() - Athlete->GetPart(FootL)->GetComponentLocation(); };
		Field.Step(12, [&] { Widest = FMath::Max(Widest, Stance().Size2D()); });
		const FVector End = Stance();
		AddInfo(FString::Printf(TEXT("Shoved at %.0f deg: feet up to %.0f cm apart, then %.0f cm wide and %.0f cm staggered"), Yaw, Widest, End.Y, End.X));
		TestTrue(TEXT("Stepped wide to catch itself"), Widest > 40);
		TestTrue(TEXT("Ends in a normal stance"), Athlete->IsUp() && End.Y > 10 && End.Y < 35 && FMath::Abs(End.X) < 15);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyArmsTest, "Leverage.Body.ArmsReachOut", PhysicsTestFlags)
bool FBodyArmsTest::RunTest(const FString&)
{
	// Facing another way and away from the origin, so that a mix-up between body and world directions shows.
	const FRotator Facing(0, 130, 0);
	auto Elbows = [&Facing](AAthlete* Athlete)
	{
		auto Out = [&](ESegment Forearm, double Side)
		{
			const FTransform Arm = Athlete->GetPart(Forearm)->GetComponentTransform();
			const FVector Elbow = Arm.TransformPositionNoScale((Segments()[Forearm].Joint - Segments()[Forearm].Centre) * 100);
			return FVector::DotProduct(Elbow - Athlete->GetPart(Chest)->GetComponentLocation(), Athlete->GetPart(Chest)->GetRightVector()) * Side;
		};
		return FMath::Min(Out(ForearmL, -1), Out(ForearmR, 1));
	};
	for (const float ImpulseNs : {60.f, 200.f})
	{
		FTestField Field;
		AAthlete* Athlete = Field.World->SpawnActor<AAthlete>(FVector(700, -400, 102.5), Facing);
		Field.Step(1.5f);
		Athlete->Shove(Facing.Vector(), ImpulseNs);
		Field.Step(0.6f);
		const double Out = Elbows(Athlete);
		AddInfo(FString::Printf(TEXT("%.0f Ns: the nearer elbow is %.0f cm out from the middle of the chest"), ImpulseNs, Out));
		TestTrue(TEXT("Elbows go out to the sides, not into the body"), Out > 26);
		Field.Step(3);
		TestEqual(TEXT("Stays up or falls as it does anywhere else"), Athlete->IsUp(), ImpulseNs < 100);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyShoveFrameRateTest, "Leverage.Body.ShoveIgnoresFrameRate", PhysicsTestFlags)
bool FBodyShoveFrameRateTest::RunTest(const FString&)
{
	// Compare at the same moment of simulated time, just after the push ends. Later on, gravity adds speed to a falling body.
	auto SpeedAfterShove = [](float FrameSeconds, int32 Frames)
	{
		FTestField Field;
		AAthlete* Athlete = StandAthlete(Field);
		Field.Step(1.5f);
		Athlete->Shove(FVector::ForwardVector, 100);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Field.World->Tick(LEVELTICK_All, FrameSeconds);
			++GFrameCounter;
		}
		return Athlete->CentreOfMassVelocity().Size2D() / 100;
	};
	const double Smooth = SpeedAfterShove(1.f / 60, 12);
	const double Choppy = SpeedAfterShove(1.f / 3, 6); // physics simulates at most 1/30 s per frame
	AddInfo(FString::Printf(TEXT("100 Ns shove, 0.2 s later: %.2f m/s at 60 fps, %.2f m/s at 3 fps"), Smooth, Choppy));
	TestTrue(TEXT("The shove moves the body"), Smooth > 0.5);
	TestNearlyEqual(TEXT("Same shove at any frame rate"), Choppy, Smooth, Smooth * 0.15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyJointsTest, "Leverage.Body.JointsStayHuman", PhysicsTestFlags)
bool FBodyJointsTest::RunTest(const FString&)
{
	// A hard fall is the worst case for joints bending the wrong way or pulling apart.
	FTestField Field;
	AAthlete* Athlete = StandAthlete(Field);
	Field.Step(1);
	Athlete->Shove(FVector(-1, 0.5, 0), 250);
	double WorstBend = 0;
	double WorstGap = 0;
	const TCHAR* BendName = TEXT("none");
	const TCHAR* GapName = TEXT("none");
	Field.Step(3, [&]
	{
		for (int32 Index = 1; Index < Count; ++Index)
		{
			const FSegmentPlan& Plan = Segments()[Index];
			const double Bend = Athlete->BendDeg(static_cast<ESegment>(Index));
			const double Over = FMath::Max(Bend - Plan.BendMaxDeg, Plan.BendMinDeg - Bend);
			const bool bHinge = Plan.SideDeg < 5;
			if (bHinge && Over > WorstBend)
			{
				WorstBend = Over;
				BendName = Plan.Name;
			}
			const UPrimitiveComponent* Child = Athlete->GetPart(static_cast<ESegment>(Index));
			const UPrimitiveComponent* Parent = Athlete->GetPart(static_cast<ESegment>(Plan.Parent));
			const FVector OnChild = Child->GetComponentTransform().TransformPositionNoScale((Plan.Joint - Plan.Centre) * 100);
			const FVector OnParent = Parent->GetComponentTransform().TransformPositionNoScale((Plan.Joint - Segments()[Plan.Parent].Centre) * 100);
			if (FVector::Dist(OnChild, OnParent) > WorstGap)
			{
				WorstGap = FVector::Dist(OnChild, OnParent);
				GapName = Plan.Name;
			}
		}
	});
	AddInfo(FString::Printf(TEXT("Worst knee or elbow overshoot %.1f deg (%s), worst joint gap %.2f cm (%s)"), WorstBend, BendName, WorstGap, GapName));
	TestTrue(TEXT("Knees and elbows never bend backwards"), WorstBend < 8);
	TestTrue(TEXT("Joints stay together"), WorstGap < 1.5);
	return true;
}

#endif
