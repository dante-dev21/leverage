#include "OneOnOneBrain.h"
#include "OneOnOne.h"

namespace
{
	constexpr double ReachAheadSeconds = 0.35; // the arms start for the tackle this long before contact
	constexpr double ArmsLengthM = 1.2;        // from body to body, where a stiff arm meets him
	constexpr double CutSeconds = 0.7;         // in which a tackler expects a runner to have made two thirds of the turn back up the field. An estimate
	constexpr float StiffArmOften = 0.6f;
	constexpr double BoundsAheadSeconds = 0.4;
	constexpr double BoundsM = 1.3;            // from the sideline, where a runner turns back in
	constexpr double CutRoomM = 4.2;           // to the sideline, or the cut goes the other way

	FVector Flat(const FVector2D& Direction, double Effort = 1)
	{
		return FVector(Direction.GetSafeNormal() * Effort, 0);
	}
}

FOneOnOneBrain::FOneOnOneBrain(int32 Seed, const FSkill& Skill)
	: ReactionSeconds(Skill.ReactionSeconds)
{
	FRandomStream Random(Seed);
	DriftSide = Random.FRand() < 0.5f ? -1 : 1;
	CutSide = Random.FRand() < 0.5f ? -1 : 1;
	bSurprise = Random.FRand() < 0.25f;
	CutDistance = Random.FRandRange(3.5f, 6.5f);
	Fake = Random.FRandRange(0.f, 0.7f);
	bPowerRun = Random.FRand() < 0.15f;
	Approach = Random.FRandRange(0.6f, 1.f);
	Commit = Random.FRandRange(0.02f, 0.25f) * Skill.Haste;
	bStiffArm = Random.FRand() < StiffArmOften;
	ArmAhead = Random.FRandRange(-0.1f, 0.5f);
}

void FOneOnOneBrain::SeeLate(FSight& Now, double Seconds)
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

FPlayerIntent FOneOnOneBrain::Defend(FSight Now, double Seconds)
{
	SeeLate(Now, Seconds);
	const FVector2D To = Now.Them - Now.Me;
	const double Distance = To.Size();
	const double Closing = FMath::Max(0.0, FVector2D::DotProduct(Now.MyVelocity - Now.TheirVelocity, To.GetSafeNormal()));
	// Aim at where he will be when they meet. He keeps his speed, but whichever way he cuts now, he wants to go up the field. A tackler who
	// expects him to go on sideways runs past in front of him, and one who leads him less comes too late for a runner he has to catch from the side.
	const double Time = FMath::Clamp(Distance / FMath::Max(4.0, Closing), 0.0, 1.0);
	const double Cutting = CutSeconds * (1 - FMath::Exp(-Time / CutSeconds)); // how much of that he still goes the way he goes now
	const FVector2D Meet = Now.Them + Now.TheirVelocity * Cutting + FVector2D(Now.TheirVelocity.Size() * (Time - Cutting), 0);

	FPlayerIntent Intent;
	if (Now.bHolding)
	{
		// Drive through him while he is in front, as low as possible. Holding on from behind, dig in: running along with him only helps him.
		Intent.Move = To.X < 0 ? Flat(To.GetSafeNormal() + FVector2D(-0.5, 0)) : FVector(-1, 0, 0);
		Intent.PadLevel = 1;
		Intent.bWrap = true;
		return Intent;
	}
	// Close in, then go through the runner low and at full speed. Slowing down to wait for the cut only gives him time.
	const bool bBeaten = Now.Me.X < Now.Them.X;
	const bool bTackle = Distance < 2 + Commit * Closing;
	Intent.Move = Flat(Meet - Now.Me, bBeaten || bTackle ? 1 : Approach);
	Intent.PadLevel = bTackle ? 0.6f : 0.f;
	Intent.bWrap = Distance < 1.6 + ReachAheadSeconds * Closing;
	return Intent;
}

FPlayerIntent FOneOnOneBrain::Carry(FSight Now, double Seconds)
{
	SeeLate(Now, Seconds);
	const FVector2D To = Now.Them - Now.Me;
	const double Distance = To.Size();

	FPlayerIntent Intent;
	FVector2D Direction(1, 0);
	if (To.X > -0.5)
	{
		if (!bCutting && !bPowerRun && Distance < CutDistance)
		{
			// Usually cut away from the side he comes from, unless there is no room there.
			bCutting = true;
			if (FMath::Abs(To.Y) > 0.3)
			{
				CutSide = (To.Y > 0) == bSurprise ? 1 : -1;
			}
			const double Room = OneOnOne::LaneHalfWidthM - Now.Me.Y * CutSide;
			CutSide = Room < CutRoomM ? -CutSide : CutSide;
		}
		if (Distance < (bPowerRun ? 2.5 : 1.3))
		{
			Direction = FVector2D(1, 0.3 * CutSide);
			Intent.PadLevel = 0.8f; // contact is coming: get low, cover the ball and drive
		}
		else
		{
			Direction = bCutting ? FVector2D(0.55, 0.85 * CutSide) : FVector2D(1, Fake * DriftSide);
		}
	}
	const double Closing = FMath::Max(0.0, FVector2D::DotProduct(Now.MyVelocity - Now.TheirVelocity, To.GetSafeNormal()));
	if (bStiffArm && Distance < ArmsLengthM + ArmAhead * Closing)
	{
		// Either the free hand covers the ball or it keeps him away.
		Intent.bStiffArm = true;
		Intent.PadLevel = 0;
	}
	const double Outside = FMath::Sign(Now.Me.Y);
	const double Edge = OneOnOne::LaneHalfWidthM - FMath::Abs(Now.Me.Y + Now.MyVelocity.Y * BoundsAheadSeconds);
	if (Edge < BoundsM && Direction.Y * Outside > -0.3)
	{
		Direction.Y = -0.8 * Outside; // stay in bounds
	}
	Intent.Move = Flat(Direction);
	return Intent;
}
