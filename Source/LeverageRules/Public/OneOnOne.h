#pragma once

#include "CoreMinimal.h"

/**
 * The rules of one on one: a ball carrier tries to cross the goal line, a defender tries to stop them, then they swap.
 * Metres. X runs from the start line towards the goal line, Y is measured from the middle of the lane.
 */
namespace OneOnOne
{
	inline constexpr double MPerYard = 0.9144;
	inline constexpr double LaneLengthM = 20 * MPerYard;
	inline constexpr double LaneHalfWidthM = 5.0;
	inline constexpr double BackLineM = -5 * MPerYard;
	inline constexpr double LineWidthM = 0.15; // a line is painted around its place, and touching it is out
	inline constexpr double StallSeconds = 3.0; // without gaining ground before the whistle
	inline constexpr int32 CarriesEach = 5;

	enum class ECall : uint8 { Live, Touchdown, Tackled, OutOfBounds, NoProgress, Fumble };

	/** Everything the rules need to see, whatever kind of body is playing. */
	struct FView
	{
		/** The ball is what has to cross the goal line. */
		FVector2D Ball = FVector2D::ZeroVector;
		/** The ground that the carrier's feet, hands or body have touched so far, from corner to corner. */
		FBox2D Trodden = FBox2D(FVector2D::ZeroVector, FVector2D::ZeroVector);
		bool bDown = false;
		bool bHasBall = true;
	};

	/** One attempt to reach the goal line. */
	class LEVERAGERULES_API FCarry
	{
	public:
		/** Call every frame. Once a call is made it stands. */
		ECall Watch(const FView& View, double Seconds);
		ECall GetCall() const { return Call; }
		/** Forward progress. A fumble gains nothing. */
		double Yards() const;
		/** What goes on the scoreboard. Stopping just short of the line must not read like reaching it. */
		int32 WholeYards() const;

	private:
		ECall Call = ECall::Live;
		double Furthest = 0;
		double Mark = 0;
		double SinceGain = 0;
	};

	struct FSide
	{
		int32 Touchdowns = 0;
		int32 Yards = 0;
		int32 Carries = 0;
	};

	/** Sides 0 and 1 take turns with the ball. Most touchdowns wins, then most yards. */
	class LEVERAGERULES_API FMatch
	{
	public:
		int32 Carrier() const { return Sides[0].Carries > Sides[1].Carries ? 1 : 0; }
		const FSide& Side(int32 Index) const { return Sides[Index]; }
		void Record(const FCarry& Carry);
		bool IsOver() const { return Sides[1].Carries >= CarriesEach; }
		/** INDEX_NONE for a tie. */
		int32 Winner() const;

	private:
		FSide Sides[2];
	};
}
