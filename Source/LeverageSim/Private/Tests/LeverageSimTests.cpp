#include "Misc/AutomationTest.h"
#include "ArmReach.h"
#include "Balance.h"
#include "BallFlight.h"
#include "BodyMechanics.h"
#include "BodyPlan.h"
#include "BodySurface.h"
#include "Support.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSupportTest, "Leverage.Sim.Support", SimTestFlags)
bool FSupportTest::RunTest(const FString&)
{
	// On all fours, a table of 1 m by 0.4 m.
	Support::FContact Corners[4];
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Corners[Index] = {FVector(Index & 1 ? 0.5 : -0.5, Index & 2 ? 0.2 : -0.2, -0.4), 0.5, 1000};
	}
	auto Total = [&] { return Corners[0].ForceN + Corners[1].ForceN + Corners[2].ForceN + Corners[3].ForceN; };
	auto Turn = [&]
	{
		FVector Sum = FVector::ZeroVector;
		for (const Support::FContact& Corner : Corners)
		{
			Sum += FVector::CrossProduct(Corner.Arm, Corner.ForceN);
		}
		return Sum;
	};
	Support::Share(Corners, FVector(0, 0, 1000), FVector::ZeroVector);
	TestTrue(TEXT("Carries the weight"), FMath::Abs(Total().Z - 1000) < 30 && Turn().Size() < 10);
	TestTrue(TEXT("Evenly"), FMath::Abs(Corners[0].ForceN.Z - Corners[3].ForceN.Z) < 10);
	Support::Share(Corners, FVector(0, 0, 1000), FVector(0, -200, 0));
	TestTrue(TEXT("Pushes harder in front to lift the chest"), Corners[1].ForceN.Z > Corners[0].ForceN.Z + 100 && Turn().Y < -170);
	Support::Share(Corners, FVector(2000, 0, 1000), FVector(0, 0, 0));
	bool bHonest = true;
	for (const Support::FContact& Corner : Corners)
	{
		bHonest &= Corner.ForceN.Z >= 0 && Corner.ForceN.Z <= 1000 && Corner.ForceN.Size2D() <= 0.5 * Corner.ForceN.Z + 0.01;
	}
	TestTrue(TEXT("Never pulls, and never pushes harder to the side than it grips"), bHonest);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodyPlanTest, "Leverage.Sim.BodyPlan", SimTestFlags)
bool FBodyPlanTest::RunTest(const FString&)
{
	const FSegmentPlan& Arm = BodyPlan::Segments()[BodyPlan::UpperArmR]; // bends from -170 to 50 degrees
	TestEqual(TEXT("A bend the shoulder has stays as it is"), BodyPlan::NearestBendDeg(Arm, -90), -90.0);
	TestEqual(TEXT("A little past straight up stays up"), BodyPlan::NearestBendDeg(Arm, 170), -170.0);
	TestEqual(TEXT("and so does far past it"), BodyPlan::NearestBendDeg(Arm, 140), -170.0);
	TestEqual(TEXT("Behind the back stays down"), BodyPlan::NearestBendDeg(Arm, 100), 50.0);
	const FSegmentPlan& Knee = BodyPlan::Segments()[BodyPlan::ShankR]; // from 0 to 140
	TestEqual(TEXT("A knee does not bend the wrong way"), BodyPlan::NearestBendDeg(Knee, -10), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBalanceTest, "Leverage.Sim.Balance", SimTestFlags)
bool FBalanceTest::RunTest(const FString&)
{
	const FVector2D Capture = Balance::CapturePoint(FVector2D::ZeroVector, FVector2D(1, 0), 1.0);
	TestNearlyEqual(TEXT("1 m/s at 1 m high comes to rest 32 cm on"), Capture.X, 0.319, 0.001);
	TestTrue(TEXT("Standing on the capture point stops the body"), Balance::PredictCapture(Capture, Capture, 1.0, 0.5).Equals(Capture, 1e-6));
	TestTrue(TEXT("Standing short of it makes it run away"), Balance::PredictCapture(Capture, FVector2D::ZeroVector, 1.0, 0.3).X > Capture.X * 2);

	const FVector Hip(0, 0, 0.98);
	const FVector Ankle(0.2, 0.1, 0.15); // 86 cm away, for a 90 cm leg
	const Balance::FLegPose Leg = Balance::SolveLeg(Hip, Ankle, FVector::ForwardVector, 0.46, 0.44);
	const FVector Knee = Hip - Leg.Thigh.GetAxisZ() * 0.46;
	TestTrue(TEXT("The leg reaches the ankle"), (Knee - Leg.Shank.GetAxisZ() * 0.44).Equals(Ankle, 1e-4));
	TestTrue(TEXT("The knee points forward"), Knee.X > (Hip.X + Ankle.X) * 0.5);
	const FQuat Bend = Leg.Thigh.Inverse() * Leg.Shank;
	TestTrue(TEXT("The knee bends like a hinge, the right way"), FMath::Abs(Bend.GetAxisY().Y - 1) < 1e-4 && Bend.GetTwistAngle(FVector::RightVector) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmReachTest, "Leverage.Sim.ArmReach", SimTestFlags)
bool FArmReachTest::RunTest(const FString&)
{
	const FVector Shoulder(0, 0.2, 1.4);
	const FVector Out(0, 1, -0.4);
	const FVector Hand(0.4, 0.1, 1.2);
	const ArmReach::FArmPose Arm = ArmReach::SolveArm(Shoulder, Hand, Out, 0.29, 0.35);
	const FVector Elbow = Shoulder - Arm.UpperArm.GetAxisZ() * 0.29;
	TestTrue(TEXT("The hand gets there"), (Elbow - Arm.Forearm.GetAxisZ() * 0.35).Equals(Hand, 1e-4));
	TestTrue(TEXT("The elbow points outwards"), Elbow.Y > Shoulder.Y);
	const FQuat Bend = Arm.UpperArm.Inverse() * Arm.Forearm;
	TestTrue(TEXT("The elbow bends like a hinge, the right way"), FMath::Abs(Bend.GetAxisY().Y - 1) < 1e-4 && Bend.GetTwistAngle(FVector::RightVector) < 0);

	const ArmReach::FArmPose Far = ArmReach::SolveArm(Shoulder, Shoulder + FVector(3, 0, 0), Out, 0.29, 0.35);
	TestTrue(TEXT("Out of reach, the arm points at it"), (-Far.UpperArm.GetAxisZ()).X > 0.95 && (-Far.Forearm.GetAxisZ()).X > 0.95);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBodySurfaceTest, "Leverage.Sim.BodySurface", SimTestFlags)
bool FBodySurfaceTest::RunTest(const FString&)
{
	const FSegmentPlan& Waist = BodyPlan::Segments()[BodyPlan::Abdomen]; // 20 cm deep, 28 wide, 18 high
	const BodyPlan::FSkinSpot Back = BodyPlan::NearestSkin(Waist, FVector(-0.13, 0.05, 0.02));
	TestTrue(TEXT("The back faces backwards"), Back.Normal.Equals(FVector(-1, 0, 0), 1e-6) && Back.Spot.Equals(FVector(-0.1, 0.05, 0.02), 1e-6));
	TestNearlyEqual(TEXT("3 cm away"), Back.DistanceM, 0.03, 1e-6);
	const BodyPlan::FSkinSpot Corner = BodyPlan::NearestSkin(Waist, FVector(0.2, 0.24, 0));
	TestTrue(TEXT("Corners are round"), Corner.Normal.X > 0.5 && Corner.Normal.Y > 0.5);
	const BodyPlan::FSkinSpot Inside = BodyPlan::NearestSkin(Waist, FVector(0.02, 0.12, 0.085));
	TestTrue(TEXT("From inside, out through the side and never through the end"), Inside.DistanceM < 0 && Inside.Normal.Equals(FVector(0, 1, 0), 1e-6));
	const BodyPlan::FSkinSpot Above = BodyPlan::NearestSkin(Waist, FVector(0.1, 0, 0.12));
	TestTrue(TEXT("Past the end, the way off is straight on"), Above.Normal.Equals(FVector(0, 0, 1), 1e-6) && Above.Spot.Equals(FVector(0.1, 0, 0.09), 1e-6));

	const BodyPlan::FSkinSpot Shin = BodyPlan::NearestSkin(BodyPlan::Segments()[BodyPlan::ShankL], FVector(0, -0.2, 0.1));
	TestTrue(TEXT("A shin is round"), Shin.Spot.Equals(FVector(0, -0.055, 0.1), 1e-6));
	const BodyPlan::FSkinSpot Toes = BodyPlan::NearestSkin(BodyPlan::Segments()[BodyPlan::FootL], FVector(0.17, 0, 0.04));
	TestTrue(TEXT("A foot ends at the toes"), Toes.Normal.X > 0.9 && FMath::IsNearlyEqual(Toes.Spot.X, 0.14, 1e-6));
	return true;
}

#endif
