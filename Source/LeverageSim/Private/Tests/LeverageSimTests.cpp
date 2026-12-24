#include "Misc/AutomationTest.h"
#include "BallFlight.h"
#include "BodyMechanics.h"

#if WITH_DEV_AUTOMATION_TESTS

static constexpr EAutomationTestFlags SimTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBallAeroTest, "Leverage.Sim.BallAero", SimTestFlags)
bool FBallAeroTest::RunTest(const FString&)
{
	const FBallParams P;
	const FVector V(20, 0, 0);
	const FBallAero Nose = BallFlight::ComputeAero(P, V, FVector::ForwardVector);
	const FBallAero Side = BallFlight::ComputeAero(P, V, FVector::RightVector);
	TestTrue(TEXT("Drag opposes motion"), Nose.ForceN.X < 0);
	TestTrue(TEXT("A broadside ball drags more"), Side.ForceN.X < Nose.ForceN.X);
	TestTrue(TEXT("A perfect spiral has no overturning torque"), Nose.TorqueNm.IsNearlyZero());

	const FVector NoseUp = FVector(1, 0, 0.3).GetSafeNormal();
	const FBallAero Up = BallFlight::ComputeAero(P, V, NoseUp);
	TestTrue(TEXT("Nose up gives lift"), Up.ForceN.Z > 0);
	TestTrue(TEXT("Torque pushes the nose further up"), FVector::CrossProduct(Up.TorqueNm, NoseUp).Z > 0);
	const FBallAero Flipped = BallFlight::ComputeAero(P, V, -NoseUp);
	TestTrue(TEXT("Either nose can lead"), Up.ForceN.Equals(Flipped.ForceN) && Up.TorqueNm.Equals(Flipped.TorqueNm));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBallCarryTest, "Leverage.Sim.BallCarry", SimTestFlags)
bool FBallCarryTest::RunTest(const FString&)
{
	const FBallParams P;
	FBallParams Vacuum;
	Vacuum.AirDensity = 0;
	TestNearlyEqual(TEXT("No air matches the textbook range"), BallFlight::PredictCarryM(Vacuum, 20, 45), 400.0 / 9.81, 0.3);
	const double Tight = BallFlight::PredictCarryM(P, 25, 40);
	const double Wobbly = BallFlight::PredictCarryM(P, 25, 40, 35);
	TestTrue(TEXT("Air shortens a throw"), Tight < BallFlight::PredictCarryM(Vacuum, 25, 40));
	TestTrue(TEXT("Wobble costs distance"), Wobbly < Tight * 0.9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyMechanicsTest, "Leverage.Sim.BodyMechanics", SimTestFlags)
bool FBodyMechanicsTest::RunTest(const FString&)
{
	const double High = BodyMechanics::MaxSustainedPushN(100, 0.25, 1.2, 1.0);
	const double Low = BodyMechanics::MaxSustainedPushN(100, 0.6, 0.8, 1.0);
	TestTrue(TEXT("Lower contact pushes harder"), Low > High * 2);
	TestTrue(TEXT("A push never beats traction"), BodyMechanics::MaxSustainedPushN(100, 5, 0.5, 0.8) <= 100 * 9.81 * 0.8 + 0.01);
	TestTrue(TEXT("Drive fades with speed"), BodyMechanics::DriveForceAtSpeedN(900, 8, 9) < BodyMechanics::DriveForceAtSpeedN(900, 2, 9));
	return true;
}

#endif
