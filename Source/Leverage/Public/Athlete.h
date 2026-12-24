#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BodyPlan.h"
#include "Athlete.generated.h"

class UPhysicsConstraintComponent;
class UPrimitiveComponent;

/**
 * An athlete made of 16 rigid parts and 15 joints driven by muscles with limited strength.
 * Nothing holds the body up except its own legs pushing on the ground.
 */
UCLASS()
class LEVERAGE_API AAthlete : public AActor
{
	GENERATED_BODY()

public:
	AAthlete();

	virtual void Tick(float DeltaSeconds) override;

	/** Pushes the chest the way hands would: spread over a fraction of a second. */
	void Shove(const FVector& Direction, float ImpulseNs);

	/** False once balance is lost and the body is falling or down. */
	bool IsUp() const { return bUp; }

	FVector CentreOfMass() const;
	FVector CentreOfMassVelocity() const;
	/** Where the feet would have to be to come to rest, relative to where they are. Body axes, metres. */
	FVector2D BalanceError() const { return Balance; }
	double BendDeg(BodyPlan::ESegment Segment) const;
	UPrimitiveComponent* GetPart(BodyPlan::ESegment Segment) const { return Parts[Segment]; }

	UPROPERTY(EditAnywhere) float MassKg = 100.f;

protected:
	virtual void BeginPlay() override;

private:
	void ConnectJoint(int32 Index);
	/** Aims the muscles of one joint. Activation scales their strength and stiffness. */
	void SetMuscle(int32 Index, double BendDeg, double SideDeg, double Activation);
	void UpdateBalance(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPrimitiveComponent>> Parts;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPhysicsConstraintComponent>> Joints;

	FVector2D Balance = FVector2D::ZeroVector;
	FVector ShoveForceN = FVector::ZeroVector;
	float ShoveTimeLeft = 0.f;
	float OffBalanceTime = 0.f;
	bool bUp = true;
};
