#include "BlockDrill.h"

BlockDrill::ECall BlockDrill::FRush::Watch(const FView& View, double Seconds)
{
	if (Call != ECall::Live)
	{
		return Call;
	}
	Clock += Seconds;
	const double Side = LaneHalfWidthM - LineWidthM * 0.5;
	if (View.Trodden.bIsValid && (View.Trodden.Max.Y > Side || View.Trodden.Min.Y < -Side))
	{
		return Call = ECall::OutOfLane;
	}
	// Falling onto the spot in time still counts.
	if (FVector2D::Distance(View.Rusher, FVector2D(SpotM, 0)) < SpotRadiusM)
	{
		return Call = ECall::GotThere;
	}
	if (View.bDown)
	{
		return Call = ECall::PutDown;
	}
	return Call = Clock > SecondsToGetThere ? ECall::TooLate : ECall::Live;
}

void BlockDrill::FMatch::Record(const FRush& Rush)
{
	++Won[Rush.GetCall() == ECall::GotThere ? 1 - Blocker() : Blocker()];
	++Tries;
}

int32 BlockDrill::FMatch::Winner() const
{
	return Won[0] == Won[1] ? INDEX_NONE : Won[0] > Won[1] ? 0 : 1;
}
