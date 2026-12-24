#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OneOnOne.h"
#include "MatchShow.generated.h"

class AAthlete;
class AChaseCamera;
class AOneOnOneReferee;
class APlayerController;
class AReplay;
class UHitWatch;
class UMatchSound;

/**
 * Everything around the match that is only there to be heard and seen: sound, a camera that feels a hard hit, and the replay.
 * It watches the players after physics and never steers, pushes or moves them. The one thing it may ask of the referee is
 * when the next carry starts.
 */
UCLASS()
class AMatchShow : public AActor
{
	GENERATED_BODY()

public:
	/** How a carry ended, for the board. */
	struct FResult
	{
		int32 Side;
		OneOnOne::ECall Call;
		int32 Yards;
	};

	AMatchShow();
	/** The camera may be missing, as in a test. */
	void Watch(AOneOnOneReferee* InReferee, AChaseCamera* InCamera);
	virtual void Tick(float DeltaSeconds) override;

	bool IsReplaying() const;
	void SkipReplay();
	const AReplay* GetReplay() const { return Replay; }
	/** The carries of this match so far. */
	const TArray<FResult>& GetResults() const { return Results; }

	static bool WantsSound();
	static bool WantsReplays();
	/** The switch lev.Push, which the B key turns. */
	static bool WantsQuickFeet();
	/** Any key or button but those that switch something. A moved stick is not a button. */
	static bool PressedAnything(const APlayerController& Player, bool bMouseToo);

private:
	void ReadKeys(APlayerController* Player);
	void StartCarry();
	void BlowWhistle();
	void HearAndSee(float DeltaSeconds);
	void HearBall(float DeltaSeconds);
	void FeelMood(float DeltaSeconds);
	void Play(const struct FHit& Hit);
	AAthlete* Carrier() const { return Players[0]; }
	AAthlete* Defender() const { return Players[1]; }

	UPROPERTY() TObjectPtr<AOneOnOneReferee> Referee;
	UPROPERTY() TObjectPtr<AChaseCamera> Camera;
	UPROPERTY() TObjectPtr<UHitWatch> Hits;
	UPROPERTY() TObjectPtr<UMatchSound> Sound;
	UPROPERTY() TObjectPtr<AReplay> Replay;
	UPROPERTY() TObjectPtr<AAthlete> Players[2]; // the carrier first

	TArray<FResult> Results;
	int32 PhaseBefore = -1;
	float WhistleTime = 0;    // since it blew
	bool bReplayDue = false;
	float ReplayTime = 0;     // since it began
	double BallFell = 0;      // cm/s downwards in the last frame

	float Mood = 0;           // of the crowd, 0 to 1
	float Thrill = 0;         // what is left of the last thing they shouted at
	float HeldFor = 0;        // seconds the tackler has had hold of him
	bool bBroke = false;      // out of a tackle, in this carry
};
