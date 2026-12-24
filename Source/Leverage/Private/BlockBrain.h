#pragma once

#include "CoreMinimal.h"
#include "OneOnOneBrain.h"

/**
 * Computer players for the blocking drill. Like the ones in one on one they steer only through intent, and see the opponent
 * a fifth of a second late. Lane coordinates, see BlockDrill.h.
 */
class FBlockBrain
{
public:
	explicit FBlockBrain(int32 Seed);

	FPlayerIntent Block(FSight Now, double Seconds);
	FPlayerIntent Rush(FSight Now, double Seconds);

private:
	struct FMemory
	{
		double Time;
		FVector2D Place;
		FVector2D Velocity;
	};

	/** Replaces the opponent in the view with where this player believes they are. */
	void SeeLate(FSight& Now, double Seconds);

	double Clock = 0;
	TArray<FMemory> Seen;

	// How this rusher plans to get past. Changes every try.
	bool bBull;      // through the blocker instead of around him
	double Edge;     // -1 or 1, the side he goes around
	double Fake;     // how far the first steps go to the other side
	double Low;      // pads when he meets the blocker

	// How this blocker sets. Changes every try.
	double Set;      // how near he lets the rusher come before he goes to meet him, m
	double Sink;     // pads
};
