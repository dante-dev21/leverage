#include "OneOnOne.h"

OneOnOne::ECall OneOnOne::FCarry::Watch(const FView& View, double Seconds)
{
	if (Call != ECall::Live)
	{
		return Call;
	}
	if (!View.bHasBall)
	{
		return Call = ECall::Fumble;
	}
	// The sideline comes first: a player who steps out has not scored, wherever the ball is. In the air nobody is out.
	const double Side = LaneHalfWidthM - LineWidthM * 0.5;
	if (View.Trodden.Max.Y > Side || View.Trodden.Min.Y < -Side || View.Trodden.Min.X < BackLineM + LineWidthM * 0.5)
	{
		return Call = ECall::OutOfBounds;
	}
	Furthest = FMath::Clamp(View.Ball.X, Furthest, LaneLengthM);
	// Someone who has set foot in the end zone may hold the ball out over the sideline.
	if (View.Ball.X >= LaneLengthM && (FMath::Abs(View.Ball.Y) <= LaneHalfWidthM || View.Trodden.Max.X >= LaneLengthM))
	{
		return Call = ECall::Touchdown;
	}
	if (View.bDown)
	{
		return Call = ECall::Tackled;
	}
	SinceGain += Seconds;
	if (Furthest > Mark + 0.5)
	{
		Mark = Furthest;
		SinceGain = 0;
	}
	return Call = SinceGain > StallSeconds ? ECall::NoProgress : ECall::Live;
}

double OneOnOne::FCarry::Yards() const
{
	return Call == ECall::Fumble ? 0 : Furthest / MPerYard;
}

int32 OneOnOne::FCarry::WholeYards() const
{
	return FMath::FloorToInt32(Yards() + 0.001);
}

void OneOnOne::FMatch::Record(const FCarry& Carry)
{
	FSide& Now = Sides[Carrier()];
	Now.Touchdowns += Carry.GetCall() == ECall::Touchdown;
	Now.Yards += Carry.WholeYards();
	++Now.Carries;
}

int32 OneOnOne::FMatch::Winner() const
{
	if (Sides[0].Touchdowns != Sides[1].Touchdowns)
	{
		return Sides[0].Touchdowns > Sides[1].Touchdowns ? 0 : 1;
	}
	return Sides[0].Yards == Sides[1].Yards ? INDEX_NONE : Sides[0].Yards > Sides[1].Yards ? 0 : 1;
}
