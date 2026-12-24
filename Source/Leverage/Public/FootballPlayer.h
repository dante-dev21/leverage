#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "FootballPlayer.generated.h"

class AFootball;
class UCapsuleComponent;
class UPhysicsConstraintComponent;
class UStaticMeshComponent;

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
};

/** Physical attributes. These are ratings in real units: no hidden dice rolls. */
USTRUCT(BlueprintType)
struct FAthleteProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MassKg = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float TopSpeedMps = 8.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DriveForceN = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BalanceTorqueNm = 350.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float GripForceN = 1800.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float BallGripN = 350.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float CleatFriction = 1.f;
};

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
	void ReleaseWrap();
	float TiltDeg() const;

	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* Other, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Legs;
	UPROPERTY(EditAnywhere) FAthleteProfile Profile;
	UPROPERTY() TObjectPtr<AFootballPlayer> WrapTarget;
	UPROPERTY() TObjectPtr<UPhysicsConstraintComponent> BallHold;
	UPROPERTY() TObjectPtr<AFootball> Ball;

	FLinearColor JerseyColor = FLinearColor::White;
	EStance Stance = EStance::OnFeet;
	float StanceTime = 0.f;
	bool bGrounded = false;
	FVector FootForceN = FVector::ZeroVector;
	double EngagedUntil = 0.0;
	double NextWrapTime = 0.0;
	/** Where the hands hold, in each body's own space. */
	FVector WrapOnSelf = FVector::ZeroVector;
	FVector WrapOnTarget = FVector::ZeroVector;
};
