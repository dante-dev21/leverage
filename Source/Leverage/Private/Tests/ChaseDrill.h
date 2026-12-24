#pragma once

#include "OneOnOneBrain.h"
#include "PairField.h"
#include "SimUnits.h"

#if WITH_DEV_AUTOMATION_TESTS

/** The computer's defender goes for a carrier who runs straight on. Used by the test and by the tool that measures. */
struct FChaseDrill
{
	struct FResult
	{
		bool bHeld = false;
		bool bDown = false;
		bool bLost = false;
		double HeldFor = 0; // s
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
		Pair.Run(4, [&]
		{
			const double Apart = FVector2D::Distance(Place(Pair.Runner), Place(Pair.Tackler));
			// Where he goes down the ball is dead, also when he gets up again.
			Result.Metres = Pair.Runner->IsDown() ? Result.Metres : (Pair.Runner->CentreOfMass().X - Start.X) * SimUnits::MPerCm;
			Result.Nearest = FMath::Min(Result.Nearest, Apart);
			Result.bHeld |= Pair.Tackler->IsWrapping();
			Result.HeldFor += Pair.Tackler->IsWrapping() ? 1 / Rate : 0;
			Result.bDown |= !Pair.Runner->IsUp();
			Pair.Runner->Intent.Move = FVector(1, 0, 0);
			Pair.Runner->Intent.bStiffArm = bStiffArm && Apart < 2.5;
			Pair.Tackler->Intent = Brain.Defend({Place(Pair.Tackler), Speed(Pair.Tackler), Place(Pair.Runner), Speed(Pair.Runner), Pair.Tackler->IsWrapping()}, 1 / Rate);
		});
		Result.bLost = !Pair.Runner->GetBall();
		return Result;
	}
};

#endif
