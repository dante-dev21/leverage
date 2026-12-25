#pragma once

#include "OneOnOneBrain.h"
#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The computer's defender goes for a carrier who runs straight on. Used by the test and by the tool that measures. */
struct FChaseDrill
{
	struct FResult
	{
		bool bHeld = false;
		bool bDown = false;
		bool bLost = false;
		double HeldFor = 0; // until he is down, s
		double ArmFor = 0;  // of that by nothing but an arm of his
		double Twist = 0;   // of the defender's shoulders against his hips, the most before they touch, degrees
		double Nearest = 100; // between the bodies, m
		double Metres = 0;  // carried, until he is down
	};

	/** AheadM and SideM are where the defender starts, seen from the carrier: ahead, and to his right. Every seed starts a little differently. */
	static FResult Run(float Rate, double AheadM, double SideM, int32 Seed, bool bStiffArm)
	{
		FPairField Pair(0, 0, Rate, 180, 0);
		const FVector Start = Pair.Runner->GetActorLocation();
		Pair.Tackler->Destroy();
		Pair.Tackler = Pair.Field.World->SpawnActor<AAthlete>(Start + FVector(AheadM, SideM + 0.02 * ((Seed - 1) % 24 - 12), 0) * SimUnits::CmPerM, FRotator(0, SideM > 0 ? -90 : 90, 0));
		Pair.HandBall(); // under the right arm, so the left one is free
		Pair.Run(1);
		FOneOnOneBrain Brain(Seed);
		auto Place = [](const AAthlete* Who) { return FVector2D(Who->CentreOfMass()) * SimUnits::MPerCm; };
		auto Speed = [](const AAthlete* Who) { return FVector2D(Who->CentreOfMassVelocity()) * SimUnits::MPerCm; };
		FResult Result;
		bool bTouched = false;
		auto Watch = [&]
		{
			const double Apart = FVector2D::Distance(Place(Pair.Runner), Place(Pair.Tackler));
			// Where he goes down the ball is dead, also when he gets up again.
			Result.Metres = Pair.Runner->IsDown() ? Result.Metres : (Pair.Runner->CentreOfMass().X - Start.X) * SimUnits::MPerCm;
			Result.Nearest = FMath::Min(Result.Nearest, Apart);
			Result.bHeld |= Pair.Tackler->IsWrapping();
			Result.HeldFor += Pair.Tackler->IsWrapping() ? 1 / Rate : 0;
			if (Pair.Tackler->Intent.bWrap && !bTouched)
			{
				Result.Twist = FMath::Max(Result.Twist, FMath::Abs(FMath::FindDeltaAngleDegrees(Pair.Tackler->GetPart(BodyPlan::Pelvis)->GetForwardVector().Rotation().Yaw, Pair.Tackler->GetPart(BodyPlan::Chest)->GetForwardVector().Rotation().Yaw)));
			}
			bTouched |= Pair.Tackler->IsInTouch();
			bool bOnlyArm = Pair.Tackler->IsWrapping();
			for (const int32 Hand : {0, 1})
			{
				const int32 Part = Pair.Tackler->HeldPart(Hand);
				bOnlyArm &= Part == INDEX_NONE || (Part >= BodyPlan::UpperArmL && Part <= BodyPlan::HandR);
			}
			Result.ArmFor += bOnlyArm ? 1 / Rate : 0;
			Result.bDown |= !Pair.Runner->IsUp();
			Pair.Runner->Intent.Move = FVector(1, 0, 0);
			Pair.Runner->Intent.bStiffArm = bStiffArm && Apart < 2.5;
			Pair.Tackler->Intent = Brain.Defend({Place(Pair.Tackler), Speed(Pair.Tackler), Place(Pair.Runner), Speed(Pair.Runner), Pair.Tackler->IsWrapping()}, 1 / Rate);
		};
		// Nothing that is counted changes any more once he is down.
		for (int32 Frame = 0; Frame < FMath::RoundToInt(4 * Rate) && !(Result.bDown && Pair.Runner->IsDown()); ++Frame)
		{
			Pair.Run(1 / Rate, Watch);
		}
		Result.bLost = !Pair.Runner->GetBall();
		return Result;
	}
};

#endif
