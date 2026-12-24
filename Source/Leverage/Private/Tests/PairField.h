#pragma once

#include "Athlete.h"
#include "Football.h"
#include "TestField.h"
#include "Components/SphereComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Two athletes face to face in their own world. The field runs at any frame rate. */
struct FPairField
{
	FTestField Field;
	float Rate;
	FRotator Facing;
	AAthlete* Tackler;
	AAthlete* Runner;
	AFootball* Ball = nullptr;
	double Clock = 0;
	TFunction<void()> Each;

	/** ApartM is between the middles of the bodies. The runner's turn is relative to looking at the tackler. */
	FPairField(double ApartM, float Yaw = 0, float InRate = 60, float RunnerTurn = 0, double AsideM = 0) : Rate(InRate), Facing(0, Yaw, 0)
	{
		// Away from the origin, so that a mix-up between body and world directions shows.
		const FVector Spot(300, -200, 102.5);
		Tackler = Field.World->SpawnActor<AAthlete>(Spot, Facing);
		Runner = Field.World->SpawnActor<AAthlete>(Spot + Direction(0) * ApartM * 100 + Direction(90) * AsideM * 100, Facing + FRotator(0, 180 + RunnerTurn, 0));
	}

	FVector Direction(double Degrees) const { return FRotator(0, Facing.Yaw + Degrees, 0).Vector(); }

	/** Gives the runner a ball, under the right arm unless told otherwise. */
	bool HandBall(bool bLeft = false)
	{
		const FVector Beside = Runner->GetActorLocation() + Runner->GetActorRightVector() * (bLeft ? -60 : 60);
		Ball = Field.World->SpawnActor<AFootball>(Beside, FRotator::ZeroRotator);
		return Runner->TakeBall(Ball);
	}

	void Run(double Seconds, TFunctionRef<void()> Watch = [] {})
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * Rate); ++Frame)
		{
			Field.World->Tick(LEVELTICK_All, 1.f / Rate);
			++GFrameCounter;
			Clock += 1.0 / Rate;
			if (Each)
			{
				Each();
			}
			Watch();
		}
	}
};

#endif
