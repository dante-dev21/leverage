#pragma once

#include "CoreMinimal.h"

/**
 * The rules of the blocking drill: a rusher tries to reach a spot behind a blocker before time runs out, then they swap.
 * Metres. X runs from where the rusher starts towards the spot, Y is measured from the middle of the lane.
 */
namespace BlockDrill
{
	inline constexpr double BlockerM = 2.0;       // from the rusher at the start
	inline constexpr double SpotM = BlockerM + 5; // from the rusher at the start
	inline constexpr double SpotRadiusM = 0.6;
	inline constexpr double LaneHalfWidthM = 3;
	inline constexpr double LineWidthM = 0.1;     // a line is painted around its place, and touching it is out
	inline constexpr double SecondsToGetThere = 4;
	inline constexpr int32 RushesEach = 4;

	enum class ECall : uint8 { Live, GotThere, TooLate, PutDown, OutOfLane };

	/** Everything the rules need to see of the rusher. */
	struct FView
	{
		FVector2D Rusher = FVector2D::ZeroVector;
		/** The ground that his feet, hands or body have touched so far, from corner to corner. */
		FBox2D Trodden = FBox2D(ForceInit);
		bool bDown = false;
	};

	/** One attempt to reach the spot. */
	class LEVERAGERULES_API FRush
	{
	public:
		/** Call every frame. Once a call is made it stands. */
		ECall Watch(const FView& View, double Seconds);
		ECall GetCall() const { return Call; }
		double SecondsLeft() const { return FMath::Max(0.0, SecondsToGetThere - Clock); }

	private:
		ECall Call = ECall::Live;
		double Clock = 0;
	};

	/** Sides 0 and 1 take turns to block. Whoever wins more tries, blocking and rushing together, wins. */
	class LEVERAGERULES_API FMatch
	{
	public:
		/** Side 0 blocks first. */
		int32 Blocker() const { return Tries % 2; }
		void Record(const FRush& Rush);
		int32 Wins(int32 Side) const { return Won[Side]; }
		int32 TriesPlayed() const { return Tries; }
		bool IsOver() const { return Tries >= RushesEach * 2; }
		/** INDEX_NONE for a tie. */
		int32 Winner() const;

	private:
		int32 Won[2] = {0, 0};
		int32 Tries = 0;
	};
}
