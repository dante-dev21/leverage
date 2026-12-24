#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float Rates[] = {30.f, 60.f, 120.f};

	double ArmBend(const AAthlete& Athlete, ESegment Forearm) { return FMath::Abs(Athlete.BendDeg(Forearm)); }

	/** How many of ten tacklers, thrown at a carrier from the side of his free arm, get hold of him within a second. */
	int32 GetHold(float Rate, float SpeedMps, float PadLevel, bool bStiffArm, int32& Down)
	{
		int32 Held = 0;
		Down = 0;
		for (const double Apart : {1.2, 1.35})
		{
			for (const double Aside : {-0.2, -0.1, 0.0, 0.1, 0.2})
			{
				FPairField Pair(Apart, 40, Rate, 90, Aside);
				Pair.HandBall();
				Pair.Run(1);
				Pair.Runner->Intent.bStiffArm = bStiffArm;
				Pair.Run(0.25);
				Pair.Tackler->Intent.bWrap = true;
				Pair.Tackler->Intent.PadLevel = PadLevel;
				Pair.Tackler->Shove(Pair.Direction(0), SpeedMps * Pair.Tackler->MassKg);
				bool bHeld = false;
				Pair.Run(1, [&] { bHeld |= Pair.Tackler->IsWrapping(); });
				Held += bHeld;
				Pair.Run(1.5);
				Down += !Pair.Runner->IsUp();
			}
		}
		return Held;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStiffArmKeepsOffTest, "Leverage.Arms.StiffArmKeepsASlowTacklerOff", PhysicsTestFlags)
bool FStiffArmKeepsOffTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		int32 Down[2], Held[2];
		for (const bool bStiffArm : {false, true})
		{
			Held[bStiffArm] = GetHold(Rate, 1, 0, bStiffArm, Down[bStiffArm]);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, tackled at 1 m/s: %d of 10 get hold within a second, %d against a stiff arm"), Rate, Held[0], Held[1]));
		if (Rate > 30) // at 30 fps the arm comes too late to matter
		{
			TestTrue(TEXT("Fewer get hold of him in time"), Held[1] <= Held[0] - 3);
		}

		const int32 Fast = GetHold(Rate, 4, 1, true, Down[1]);
		AddInfo(FString::Printf(TEXT("%.0f fps, tackled low at 4 m/s against a stiff arm: %d of 10 get hold, %d carriers go down"), Rate, Fast, Down[1]));
		TestTrue(TEXT("A fast, low tackler gets through it"), Fast >= 7 && Down[1] >= 7);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStiffArmReachTest, "Leverage.Arms.StiffArmGoesOutAndComesBack", PhysicsTestFlags)
bool FStiffArmReachTest::RunTest(const FString&)
{
	for (const bool bLeft : {false, true}) // the arm with the ball
	{
		const ESegment Free = bLeft ? HandR : HandL;
		const ESegment Elbow = bLeft ? ForearmR : ForearmL;
		FPairField Pair(0.85, 130);
		TestTrue(TEXT("Takes the ball"), Pair.HandBall(bLeft));
		auto ToHim = [&] { return FVector::Dist(Pair.Runner->GetPart(Free)->GetComponentLocation(), Pair.Tackler->GetPart(Chest)->GetComponentLocation()); };
		Pair.Run(1);
		const double Before = ToHim();
		const FVector Spot = Pair.Tackler->CentreOfMass();
		const FVector Mine = Pair.Runner->CentreOfMass();
		Pair.Runner->Intent.bStiffArm = true;
		double Straight = 180, Pushed = 0, Back = 0;
		Pair.Run(1, [&]
		{
			Straight = FMath::Min(Straight, ArmBend(*Pair.Runner, Elbow));
			Pushed = FMath::Max(Pushed, FVector::DotProduct(Pair.Tackler->CentreOfMass() - Spot, Pair.Direction(180)));
			Back = FMath::Max(Back, FVector::DotProduct(Pair.Runner->CentreOfMass() - Mine, Pair.Direction(0)));
		});
		AddInfo(FString::Printf(TEXT("Ball under the %s arm: the free hand was %.0f cm from his chest, the elbow straightens to %.0f degrees, he is pushed back %.0f cm and the carrier %.0f cm"), bLeft ? TEXT("left") : TEXT("right"), Before, Straight, Pushed, Back));
		TestTrue(TEXT("The elbow locks"), Straight < 35);
		TestTrue(TEXT("The other one feels it"), Pushed > 3);
		TestTrue(TEXT("and so does the carrier"), Back > 1);
		TestTrue(TEXT("Both stay up"), Pair.Runner->IsUp() && Pair.Tackler->IsUp());
		TestTrue(TEXT("The ball stays where it is"), Pair.Runner->GetBall() == Pair.Ball);
	}

	// With nobody near, the button does nothing.
	FPairField Alone(6, 40);
	Alone.HandBall();
	Alone.Run(1);
	const double Rest = ArmBend(*Alone.Runner, ForearmL);
	Alone.Runner->Intent.bStiffArm = true;
	Alone.Run(1);
	TestTrue(TEXT("The arm stays down with nobody near"), FMath::Abs(ArmBend(*Alone.Runner, ForearmL) - Rest) < 15);
	FPairField Near(1.35, 40);
	Near.HandBall();
	Near.Run(1);
	const double Low = Near.Runner->GetPart(HandL)->GetComponentLocation().Z;
	Near.Runner->Intent.bStiffArm = true;
	Near.Run(0.5);
	const double High = Near.Runner->GetPart(HandL)->GetComponentLocation().Z;
	Near.Runner->Intent.bStiffArm = false;
	Near.Run(1);
	const double After = Near.Runner->GetPart(HandL)->GetComponentLocation().Z;
	AddInfo(FString::Printf(TEXT("The free hand is %.0f cm high, %.0f with the button held, %.0f after letting go"), Low, High, After));
	TestTrue(TEXT("The hand comes up for someone near"), High > Low + 25);
	TestTrue(TEXT("Letting go brings it back"), After < Low + 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStiffArmCostTest, "Leverage.Arms.StiffArmLeavesTheBallToOneArm", PhysicsTestFlags)
bool FStiffArmCostTest::RunTest(const FString&)
{
	double Loose[2];
	for (const bool bStiffArm : {false, true})
	{
		// Low enough to cover the ball, with someone near enough to push away.
		FPairField Pair(1.4, 40);
		Pair.HandBall();
		Pair.Runner->Intent.PadLevel = 0.6f;
		Pair.Runner->Intent.bStiffArm = bStiffArm;
		Pair.Run(1.5);
		double& Pull = Loose[bStiffArm];
		for (Pull = 0; Pair.Runner->GetBall() && Pull < Pair.Runner->Profile.BallGripN * 4;)
		{
			Pull += 400 / Pair.Rate;
			const FVector Way = Pair.Runner->GetPart(Chest)->GetForwardVector();
			Pair.Ball->GetBody()->AddForce(Way * Pull * SimUnits::UEForcePerN);
			Pair.Runner->GetPart(Chest)->AddForce(-Way * Pull * SimUnits::UEForcePerN);
			Pair.Run(1 / Pair.Rate);
		}
	}
	AddInfo(FString::Printf(TEXT("Low, with someone near: ripped loose at %.0f N with a hand over the ball, %.0f N with that hand pushing him away"), Loose[0], Loose[1]));
	TestTrue(TEXT("The hand that pushes cannot cover the ball"), Loose[0] > Loose[1] * 1.15);
	return true;
}

#endif
