#pragma once

#include "CoreMinimal.h"
#include "BlockDrill.h"
#include "GameFramework/Actor.h"
#include "PlayerIntent.h"
#include "BlockReferee.generated.h"

class AAthlete;
class FBlockBrain;

/** Runs the blocking drill: sets the two up, starts each try, watches it through the rules and keeps score. It never pushes a player. */
UCLASS()
class LEVERAGE_API ABlockReferee : public AActor
{
	GENERATED_BODY()

public:
	enum class EPhase : uint8 { Set, Live, Whistle, Final };

	ABlockReferee();
	virtual void Tick(float DeltaSeconds) override;

	void StartMatch(int32 Seed);
	/** The lane and the spot, on the grass. */
	static void PaintLane(UWorld* World);

	EPhase GetPhase() const { return Phase; }
	const BlockDrill::FMatch& GetMatch() const { return Match; }
	const BlockDrill::FRush& GetRush() const { return Rush; }
	/** Side that blocks in the current try. */
	int32 GetBlockerSide() const { return BlockerSide; }
	AAthlete* GetPlayer(int32 Side) const { return Players[Side]; }

	/** The side a person plays, or INDEX_NONE to let the computer play both. */
	int32 HumanSide = INDEX_NONE;
	/** What that person wants. The referee passes it on while the try is live. */
	FPlayerIntent HumanIntent;

private:
	void SetUpTry();
	void Steer(float DeltaSeconds);

	BlockDrill::FMatch Match;
	BlockDrill::FRush Rush;
	EPhase Phase = EPhase::Final;
	float PhaseTime = 0.f;
	int32 BlockerSide = 0;
	FRandomStream Random;
	TSharedPtr<FBlockBrain> Brains[2];
	UPROPERTY() TObjectPtr<AAthlete> Players[2];
};
