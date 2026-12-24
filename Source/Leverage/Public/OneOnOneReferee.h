#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OneOnOne.h"
#include "PlayerIntent.h"
#include "OneOnOneReferee.generated.h"

class AAthlete;
class AFootball;
class FOneOnOneBrain;

/**
 * Runs a match of one on one: sets the players up, starts each carry, watches it through the rules and keeps score.
 * It never pushes a player or decides who wins a hit.
 */
UCLASS()
class LEVERAGE_API AOneOnOneReferee : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Set, Live, Whistle, Final };

	AOneOnOneReferee();
	virtual void Tick(float DeltaSeconds) override;

	void StartMatch(int32 Seed);

	EPhase GetPhase() const { return Phase; }
	const OneOnOne::FMatch& GetMatch() const { return Match; }
	const OneOnOne::FCarry& GetCarry() const { return Carry; }
	/** Side with the ball in the current carry. */
	int32 GetCarrierSide() const { return CarrierSide; }
	AAthlete* GetPlayer(int32 Side) const { return Players[Side]; }
	AFootball* GetBall() const { return Ball; }
	/** Makes the pause before a carry, or the one after it, end earlier or later than usual. */
	void EndPhaseIn(float Seconds) { PhaseEnds = PhaseTime + Seconds; }

	/** How well the computer on the second side thinks: 0 easy, 1 normal, 2 hard. His body is always the same. */
	static int32 GetLevel();
	static void SetLevel(int32 Level);

	/** The side a person plays, or INDEX_NONE to let the computer play both. */
	int32 HumanSide = INDEX_NONE;
	/** What that person wants. The referee passes it on while the ball is live. */
	FPlayerIntent HumanIntent;

private:
	void SetUpCarry();
	AAthlete* SetUpPlayer(int32 Side, const FVector& Where, float Yaw);
	OneOnOne::FView Look() const;
	void Steer(float DeltaSeconds);

	OneOnOne::FMatch Match;
	OneOnOne::FCarry Carry;
	EPhase Phase = EPhase::Final;
	float PhaseTime = 0.f;
	float PhaseEnds = 0.f;
	int32 CarrierSide = 0;
	FRandomStream Random;
	TSharedPtr<FOneOnOneBrain> Brains[2];
	UPROPERTY() TObjectPtr<AAthlete> Players[2];
	UPROPERTY() TObjectPtr<AFootball> Ball;
};
