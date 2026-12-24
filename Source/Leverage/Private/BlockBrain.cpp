#include "BlockBrain.h"
#include "BlockDrill.h"

namespace
{
	constexpr double ReactionSeconds = 0.2;
	constexpr double AroundM = 1.3;      // beside the blocker, on the way past: out of reach of his hands
	constexpr double InsideM = 1.0;      // from the line, or he swings out over it
	constexpr double FakeSeconds = 0.35;
	constexpr double HandsM = 1.8;       // from the blocker, when a rusher gets his hands up and shortens his steps
	constexpr double CutOffM = 0.75;     // ahead of the rusher, on his way to the spot, is where a blocker wants to be

	const FVector2D Spot(BlockDrill::SpotM, 0);

	FVector Flat(const FVector2D& Direction, double Effort = 1)
	{
		return FVector(Direction.GetSafeNormal() * Effort, 0);
	}
}

FBlockBrain::FBlockBrain(int32 Seed)
{
	FRandomStream Random(Seed);
	bBull = Random.FRand() < 0.4f;
	Edge = Random.FRand() < 0.5f ? -1 : 1;
	Fake = Random.FRandRange(0.f, 0.6f);
	Low = Random.FRandRange(0.5f, 1.f);
	Set = Random.FRandRange(1.1f, 1.7f);
	Sink = Random.FRandRange(0.4f, 0.9f);
}

void FBlockBrain::SeeLate(FSight& Now, double Seconds)
{
	Clock += Seconds;
	Seen.Add({Clock, Now.Them, Now.TheirVelocity});
	while (Seen.Num() > 1 && Seen[1].Time <= Clock - ReactionSeconds)
	{
		Seen.RemoveAt(0);
	}
	Now.Them = Seen[0].Place + Seen[0].Velocity * (Clock - Seen[0].Time);
	Now.TheirVelocity = Seen[0].Velocity;
}

FPlayerIntent FBlockBrain::Block(FSight Now, double Seconds)
{
	SeeLate(Now, Seconds);
	FPlayerIntent Intent;
	Intent.bBlock = true;
	Intent.PadLevel = static_cast<float>(Sink);
	const FVector2D ToSpot = (Spot - Now.Them).GetSafeNormal();
	const FVector2D Between = Now.Them + Now.TheirVelocity * 0.15 + ToSpot * CutOffM;
	const FVector2D Off = Between - Now.Me;
	const double Distance = FVector2D::Distance(Now.Them, Now.Me);
	if (Distance < Set)
	{
		// Go and meet him, but stay in his way.
		const FVector2D Way = (Now.Them - Now.Me).GetSafeNormal();
		const FVector2D Aside = Off - Way * (Off | Way);
		Intent.Move = FVector((Way + Aside * 3).GetClampedToMaxSize(1), 0);
	}
	else
	{
		// Wait for him, sliding along.
		Intent.Move = FVector((FVector2D(0, Off.Y) * 2).GetClampedToMaxSize(1), 0);
	}
	return Intent;
}

FPlayerIntent FBlockBrain::Rush(FSight Now, double Seconds)
{
	SeeLate(Now, Seconds);
	FPlayerIntent Intent;
	const FVector2D To = Now.Them - Now.Me;
	const double Distance = To.Size();
	const bool bPast = To.X < 0.3;
	if (bPast)
	{
		Intent.Move = Flat(Spot - Now.Me);
		return Intent;
	}
	if (bBull)
	{
		Intent.Move = Flat(Now.Them + FVector2D(1, 0) - Now.Me);
		Intent.bBlock = Distance < HandsM;
		Intent.PadLevel = Distance < HandsM + 0.5 ? static_cast<float>(Low) : 0.f;
		return Intent;
	}
	// Show him one side, then go around the other.
	const double Side = Clock < FakeSeconds * Fake ? -Edge : Edge;
	const FVector2D Beside(Now.Them.X, FMath::Clamp(Now.Them.Y + Side * AroundM, InsideM - BlockDrill::LaneHalfWidthM, BlockDrill::LaneHalfWidthM - InsideM));
	Intent.Move = Flat(Beside - Now.Me);
	return Intent;
}
