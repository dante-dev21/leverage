#include "Misc/AutomationTest.h"
#include "Football.h"
#include "FootballPlayer.h"
#include "TestField.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FPlayerField : FTestField
	{
		AFootballPlayer* Player(double X, double Yaw, float MassKg = 100.f)
		{
			AFootballPlayer* P = World->SpawnActor<AFootballPlayer>(FVector(X, 0, 105), FRotator(0, Yaw, 0));
			FAthleteProfile Profile;
			Profile.MassKg = MassKg;
			P->SetProfile(Profile, FLinearColor::White);
			return P;
		}
	};

	double SpeedX(const AFootballPlayer* P) { return P->GetBody()->GetPhysicsLinearVelocity().X / 100.0; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStandAndRunTest, "Leverage.Physics.StandAndRun", PhysicsTestFlags)
bool FStandAndRunTest::RunTest(const FString&)
{
	FPlayerField Field;
	AFootballPlayer* P = Field.Player(0, 0);
	Field.Step(2);
	AddInfo(FString::Printf(TEXT("Standing height %.1f cm, mass %.1f kg"), P->GetActorLocation().Z, P->GetBody()->GetMass()));
	TestNearlyEqual(TEXT("Stands at centre of mass height"), P->GetActorLocation().Z, 105.0, 4.0);
	P->Intent.Move = FVector::ForwardVector;
	Field.Step(4);
	AddInfo(FString::Printf(TEXT("Speed after 4 s: %.2f m/s"), SpeedX(P)));
	TestTrue(TEXT("Gets close to top speed"), SpeedX(P) > 8.5 * 0.85 && SpeedX(P) < 8.5 * 1.05);
	TestTrue(TEXT("Still on its feet"), P->GetStance() == EStance::OnFeet);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowManWinsTest, "Leverage.Physics.LowManWins", PhysicsTestFlags)
bool FLowManWinsTest::RunTest(const FString&)
{
	FPlayerField Field;
	AFootballPlayer* Low = Field.Player(-40, 0);
	AFootballPlayer* High = Field.Player(40, 180);
	Low->Intent.PadLevel = 1.f;
	Field.Step(1);
	Low->Intent.Move = FVector::ForwardVector;
	High->Intent.Move = FVector::BackwardVector;
	const double Start = High->GetActorLocation().X;
	Field.Step(2);
	const double Moved = High->GetActorLocation().X - Start;
	AddInfo(FString::Printf(TEXT("Equal players: the high man was driven back %.0f cm"), Moved));
	TestTrue(TEXT("The low man drives an equal opponent back"), Moved > 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMomentumTest, "Leverage.Physics.MomentumDecidesHits", PhysicsTestFlags)
bool FMomentumTest::RunTest(const FString&)
{
	// Same runner, same speed, different tackler mass. Nothing in the code mentions the outcome.
	auto SpeedAfterHit = [this](float TacklerMass)
	{
		FPlayerField Field;
		AFootballPlayer* Runner = Field.Player(-1000, 0);
		AFootballPlayer* Tackler = Field.Player(0, 180, TacklerMass);
		Runner->Intent.Move = FVector::ForwardVector;
		double Before = 0;
		double After = MAX_dbl;
		Field.Step(3, [&]
		{
			const double Gap = Tackler->GetActorLocation().X - Runner->GetActorLocation().X;
			Before = FMath::Max(Before, SpeedX(Runner));
			if (Gap < 100)
			{
				After = FMath::Min(After, SpeedX(Runner));
			}
		});
		AddInfo(FString::Printf(TEXT("%.0f kg tackler: runner went from %.2f to %.2f m/s"), TacklerMass, Before, After));
		return After;
	};
	const double Light = SpeedAfterHit(75);
	const double Heavy = SpeedAfterHit(150);
	TestTrue(TEXT("A heavier tackler takes away more speed"), Heavy < Light - 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWrapTest, "Leverage.Physics.WrapSlowsRunner", PhysicsTestFlags)
bool FWrapTest::RunTest(const FString&)
{
	auto Distance = [this](bool bWrap)
	{
		FPlayerField Field;
		AFootballPlayer* Runner = Field.Player(0, 0);
		AFootballPlayer* Tackler = Field.Player(-70, 0);
		Tackler->Intent.bWrap = bWrap;
		Field.Step(0.2f);
		TestEqual(TEXT("Wrap matches intent"), Tackler->IsWrapping(), bWrap);
		Runner->Intent.Move = FVector::ForwardVector;
		Field.Step(2);
		return Runner->GetActorLocation().X;
	};
	const double Free = Distance(false);
	const double Held = Distance(true);
	AddInfo(FString::Printf(TEXT("2 s run: free %.0f cm, wrapped %.0f cm"), Free, Held));
	TestTrue(TEXT("Dragging a tackler costs ground"), Held < Free * 0.75);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowWrapTest, "Leverage.Physics.LowWrapTakesTheLegs", PhysicsTestFlags)
bool FLowWrapTest::RunTest(const FString&)
{
	auto Distance = [this](float PadLevel)
	{
		FPlayerField Field;
		AFootballPlayer* Runner = Field.Player(0, 0);
		AFootballPlayer* Tackler = Field.Player(-70, 0);
		Tackler->Intent.PadLevel = PadLevel;
		Field.Step(1);
		Tackler->Intent.bWrap = true;
		Field.Step(0.2f);
		TestTrue(TEXT("Holds on"), Tackler->IsWrapping());
		Runner->Intent.Move = FVector::ForwardVector;
		Field.Step(2);
		return Runner->GetActorLocation().X;
	};
	const double High = Distance(0);
	const double Low = Distance(1);
	AddInfo(FString::Printf(TEXT("2 s run: held high %.0f cm, held low %.0f cm"), High, Low));
	TestTrue(TEXT("A low hold costs more ground"), Low < High * 0.75);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCapsuleFumbleTest, "Leverage.Physics.RippedBallIsLoose", PhysicsTestFlags)
bool FCapsuleFumbleTest::RunTest(const FString&)
{
	FPlayerField Field;
	AFootballPlayer* P = Field.Player(0, 0);
	AFootball* Ball = Field.World->SpawnActor<AFootball>(FVector(0, 0, 400), FRotator::ZeroRotator);
	Field.Step(1);
	P->TakeBall(Ball);
	Field.Step(1);
	TestTrue(TEXT("Has it"), P->GetBall() == Ball && Ball->IsHeld());
	// Far more than the grip, so that the hold breaks early in a frame.
	Ball->GetBody()->AddForce(FVector(0, 1, 0.3) * 3 * FAthleteProfile().BallGripN * 100);
	Field.Step(0.1f);
	TestNull(TEXT("Knows that he lost it"), P->GetBall());
	TestFalse(TEXT("The ball is anyone's"), Ball->IsHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarryAndThrowTest, "Leverage.Physics.CarryAndThrow", PhysicsTestFlags)
bool FCarryAndThrowTest::RunTest(const FString&)
{
	FPlayerField Field;
	AFootballPlayer* P = Field.Player(0, 0);
	AFootball* Ball = Field.World->SpawnActor<AFootball>(FVector(0, 0, 400), FRotator::ZeroRotator);
	TestTrue(TEXT("Takes the ball"), P->TakeBall(Ball));
	P->Intent.Move = FVector::ForwardVector;
	Field.Step(3);
	TestTrue(TEXT("Running alone never causes a fumble"), P->GetBall() == Ball);
	P->Intent.Move = FVector::ZeroVector;
	Field.Step(2);

	const FVector From = P->GetActorLocation();
	P->Throw(22, 28);
	TestNull(TEXT("The ball is gone"), P->GetBall());
	double Carry = 0;
	Field.Step(4, [&]
	{
		if (Carry == 0)
		{
			if (Ball->GetActorLocation().Z < 20)
			{
				Carry = (Ball->GetActorLocation().X - From.X) / 100.0;
			}
		}
	});
	AddInfo(FString::Printf(TEXT("Throw carried %.1f m"), Carry));
	TestTrue(TEXT("Carry is realistic"), Carry > 28 && Carry < 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpiralTest, "Leverage.Physics.SpiralFliesTrue", PhysicsTestFlags)
bool FSpiralTest::RunTest(const FString&)
{
	// Same throw with a slight wobble. Only the spin differs.
	struct FFlight { double Carry = 0; double WorstNose = 0; };
	auto Fly = [this](float SpinRps)
	{
		FPlayerField Field;
		AFootball* Ball = Field.World->SpawnActor<AFootball>(FVector(0, 0, 200), FRotator::ZeroRotator);
		Ball->Launch(FRotator(28, 0, 0).Vector() * 2200, SpinRps);
		Ball->GetBody()->SetPhysicsAngularVelocityInRadians(FVector(0, 1, 0), true);
		FFlight Out;
		Field.Step(3, [&]
		{
			if (Out.Carry > 0)
			{
				return;
			}
			if (Ball->GetActorLocation().Z < 60) // stop before the bounce
			{
				Out.Carry = Ball->GetActorLocation().X / 100.0;
				return;
			}
			const FVector Dir = Ball->GetBody()->GetPhysicsLinearVelocity().GetSafeNormal();
			Out.WorstNose = FMath::Max(Out.WorstNose, FMath::RadiansToDegrees(FMath::Acos(FMath::Min(1.0, FMath::Abs(Dir | Ball->GetBody()->GetForwardVector())))));
		});
		AddInfo(FString::Printf(TEXT("%.0f turns/s: carried %.1f m, nose at most %.0f deg off line"), SpinRps, Out.Carry, Out.WorstNose));
		return Out;
	};
	const FFlight Spiral = Fly(10);
	const FFlight Duck = Fly(0);
	TestTrue(TEXT("A spiral keeps its nose near the flight path"), Spiral.WorstNose < 45);
	TestTrue(TEXT("A ball without spin tumbles"), Duck.WorstNose > 60);
	TestTrue(TEXT("The spiral carries further"), Spiral.Carry > Duck.Carry + 2);
	return true;
}

#endif
