#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "PlayerIntent.h"
#include "FootballPlayer.generated.h"

class AFootball;
class UCapsuleComponent;
class USpringArmComponent;
class UPhysicsConstraintComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EStance : uint8 { OnFeet, Down, GettingUp };

/**
 * A player as one physical body on spring legs with limited strength.
 * Everything is a force with a limit, so tackles, stumbles and fumbles are outcomes and never clips.
 */
UCLASS()
class LEVERAGE_API AFootballPlayer : public APawn
{
	GENERATED_BODY()

public:
	AFootballPlayer();

	virtual void Tick(float DeltaSeconds) override;

	/** Call before BeginPlay (deferred spawn) or at any time after. */
	void SetProfile(const FAthleteProfile& InProfile, const FLinearColor& Jersey);

	bool TakeBall(AFootball* InBall);
	void DropBall();
	void Throw(float SpeedMps, float LoftDeg);

	EStance GetStance() const { return Stance; }
	bool IsWrapping() const { return WrapTarget != nullptr; }
	AFootball* GetBall() const { return Ball; }
	UCapsuleComponent* GetBody() const { return Body; }
	const FAthleteProfile& GetProfile() const { return Profile; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FPlayerIntent Intent;

protected:
	virtual void BeginPlay() override;

private:
	void ReadHumanInput();
	void UpdateStance(float DeltaSeconds);
	void ApplyLegs();
	void ApplyBalance();
	void UpdateWrap();
	void UpdateBall();
	/** How much a hold on this player leaves their legs able to do, 0 to 1. */
	void UpdateLegFreedom();
	/** Height of a tackler's hold relative to the middle of this body, cm. */
	double WrapHeightOn(const AFootballPlayer& Tackler) const;
	void ReleaseWrap();
	float TiltDeg() const;

	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Legs;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraArm;
	UPROPERTY(EditAnywhere) FAthleteProfile Profile;
	UPROPERTY() TObjectPtr<AFootballPlayer> WrapTarget;
	UPROPERTY() TObjectPtr<UPhysicsConstraintComponent> BallHold;
	UPROPERTY() TObjectPtr<AFootball> Ball;

	FLinearColor JerseyColor = FLinearColor::White;
	EStance Stance = EStance::OnFeet;
	float StanceTime = 0.f;
	bool bGrounded = false;
	float LegFreedom = 1.f;
	FVector FootForceN = FVector::ZeroVector;
	double EngagedUntil = 0.0;
	double NextWrapTime = 0.0;
	/** Where the hands hold, in each body's own space. */
	FVector WrapOnSelf = FVector::ZeroVector;
	FVector WrapOnTarget = FVector::ZeroVector;
};
