#include "BodySurface.h"

namespace
{
	constexpr double RoundM = 0.04; // of the corners of a trunk
}

BodyPlan::FSkinSpot BodyPlan::NearestSkin(const FSegmentPlan& Part, const FVector& Point)
{
	// Work with the tube along Z. Only a foot lies along X.
	const bool bAlongX = Part.bBox && Part.Size.X > Part.Size.Y && Part.Size.X > Part.Size.Z;
	auto Turn = [bAlongX](const FVector& In) { return bAlongX ? FVector(In.Z, In.Y, In.X) : In; };
	const FVector Half = Turn(Part.Size) * 0.5;
	const FVector P = Turn(Point);

	const double Round = Part.bBox ? FMath::Min3(RoundM, Half.X, Half.Y) : Half.X;
	const FVector2D Flat(Half.X - Round, Half.Y - Round);
	const FVector2D Across(P.X, P.Y);
	const FVector2D Core = FVector2D::Max(FVector2D::Min(Across, Flat), -Flat);
	FVector2D Out = Across - Core;
	double Distance = Out.Size() - Round;
	if (!Out.Normalize())
	{
		// Deep inside: out through the nearer side.
		const FVector2D Room(Flat.X - FMath::Abs(P.X), Flat.Y - FMath::Abs(P.Y));
		Out = Room.X < Room.Y ? FVector2D(P.X < 0 ? -1 : 1, 0) : FVector2D(0, P.Y < 0 ? -1 : 1);
		Distance = -Round - FMath::Min(Room.X, Room.Y);
	}
	FVector Spot(Across - Out * Distance, FMath::Clamp(P.Z, -Half.Z, Half.Z));
	FVector Normal(Out, 0);
	if (FMath::Abs(P.Z) > Half.Z)
	{
		// Past the end. Anything within the tube's width comes off over the rim, not through the middle.
		const FVector Off(Out * FMath::Max(0.0, Distance), P.Z - Spot.Z);
		Distance = Off.Size();
		Normal = Off / Distance;
	}
	return {Turn(Spot), Turn(Normal), Distance, FMath::Abs(P.Z) > Half.Z};
}
