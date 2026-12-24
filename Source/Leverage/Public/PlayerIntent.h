#pragma once

#include "CoreMinimal.h"
#include "PlayerIntent.generated.h"

/** What a player is trying to do. Humans, AI and (later) the network all steer players only through this. */
USTRUCT(BlueprintType)
struct FPlayerIntent
{
	GENERATED_BODY()

	/** World direction on the ground. Length 0 to 1 is effort. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Move = FVector::ZeroVector;
	/** 0 is upright, 1 is as low as possible. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float PadLevel = 0.f;
	/** Reach for, and hold on to, the nearest opponent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bWrap = false;
	/** With the ball: keep the nearest opponent away with the free arm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bStiffArm = false;

	/** Square up to the nearest opponent and push him with the hands, without taking hold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bBlock = false;
};

/** Physical attributes. These are ratings in real units: no hidden dice rolls. */
USTRUCT(BlueprintType)
struct FAthleteProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MassKg = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float TopSpeedMps = 8.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DriveForceN = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BalanceTorqueNm = 350.f; // the capsule player only: the jointed body balances with its legs
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float GripForceN = 1800.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BallGripN = 350.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float CleatFriction = 1.f;
};
