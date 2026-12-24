#pragma once

#include "CoreMinimal.h"
#include "FootballPlayer.h"

/** What a computer player can see. Metres, in lane coordinates (see OneOnOne.h). */
struct FSight
{
	FVector2D Me;
	FVector2D MyVelocity;
	FVector2D Them;
	FVector2D TheirVelocity;
	bool bHolding = false;
};

/** How well a computer player thinks. At every level he has the same body and obeys the same physics. */
struct FSkill
{
	double ReactionSeconds = 0.2;
	double Haste = 1; // above 1 he goes for the tackle sooner than is wise
};

/**
 * Computer players for one on one. They steer only through intent, exactly like a person at the keyboard.
 * They see the opponent late, as people do, and guess that they kept going the same way. That is why a cut can beat them.
 */
class FOneOnOneBrain
{
public:
	explicit FOneOnOneBrain(int32 Seed, const FSkill& Skill = FSkill());

	FPlayerIntent Defend(FSight Now, double Seconds);
	FPlayerIntent Carry(FSight Now, double Seconds);

private:
	struct FMemory
	{
		double Time;
		FVector2D Place;
		FVector2D Velocity;
	};

	/** Replaces the opponent in the view with where this player believes they are. */
	void SeeLate(FSight& Now, double Seconds);

	double ReactionSeconds;
	double Clock = 0;
	TArray<FMemory> Seen;

	// How this ball carrier plans to beat the defender. Changes every carry.
	double DriftSide; // before the cut
	double CutSide;
	bool bSurprise;   // cuts towards the side the defender comes from
	double CutDistance;
	double Fake;
	bool bPowerRun; // goes through the defender instead of around
	bool bCutting = false;
	bool bStiffArm;
	double ArmAhead; // how early the free arm goes out, seconds before contact. Less than none is too late

	// How this defender comes at the ball. Changes every carry.
	double Approach; // effort while still far away
	double Commit;   // how early to go for the tackle, seconds before contact
};
