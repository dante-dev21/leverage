#pragma once

#include "Camera/CameraActor.h"
#include "ChaseCamera.generated.h"

class AAthlete;

/** Follows one athlete from behind and above, without bobbing or tumbling along. */
UCLASS()
class AChaseCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AChaseCamera();
	virtual void Tick(float DeltaSeconds) override;

	/** Looks down the field, or keeps the opponent in view. Cuts straight to a new athlete. */
	void Follow(const AAthlete* InMine, const AAthlete* InOpponent, bool bInFaceOpponent);
	/**
	 * Where a stick points for whoever steers by this view, X forward and Y right. While the view swings round to someone who got past,
	 * back and sideways each go on meaning what they meant when they were pressed, until they are let go.
	 */
	FVector Steer(const FVector& Stick);
	/** Shakes the picture for a moment, less the further away it happened. Hard runs from 0 to 1. Steering does not notice. */
	void Jolt(const FVector& Where, float Hard);

private:
	FVector Focus() const;
	double WantedYaw() const;

	TWeakObjectPtr<const AAthlete> Mine;
	TWeakObjectPtr<const AAthlete> Opponent;
	bool bFaceOpponent = false;
	FVector At = FVector::ZeroVector; // what it looks at, cm
	double Yaw = 0;
	FVector HeldBack = FVector::ZeroVector; // where the key goes, zero while it is not held
	FVector HeldSide = FVector::ZeroVector;
	double SideSign = 0;                    // left or right
	float Shake = 0;                        // 0 to 1, dies away
	float ShakeTime = 0;
};
