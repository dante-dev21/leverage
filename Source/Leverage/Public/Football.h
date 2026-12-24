#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BallFlight.h"
#include "Football.generated.h"

class USphereComponent;
struct FBodyInstance;
class UStaticMeshComponent;

/** A rigid-body football. Air force and torque come from LeverageSim; everything else is Chaos. */
UCLASS()
class LEVERAGE_API AFootball : public AActor
{
	GENERATED_BODY()

public:
	AFootball();

	virtual void Tick(float DeltaSeconds) override;

	/** The instant the ball leaves the hand. Velocity is cm/s, spin is turns per second about the long axis. */
	void Launch(const FVector& Velocity, float SpinRps);

	void SetHeld(bool bInHeld);
	bool IsHeld() const { return bHeld; }
	/** Seconds since the ball last left someone's hands. */
	float TimeLoose() const;

	USphereComponent* GetBody() const { return Body; }

protected:
	virtual void BeginPlay() override;

private:
	/** Once a frame. The push then stays the same for all of that frame's physics steps. */
	void ApplyAir();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> NoseFront;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> NoseBack;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Visual;

	FBallParams Params;
	bool bHeld = false;
	double LooseSince = -1000.0;
};
