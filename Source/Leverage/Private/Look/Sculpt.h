#pragma once

#include "CoreMinimal.h"

/**
 * A small modelling kit for shapes made in code. Solids are laid down like clay, then a skin of triangles is stretched
 * over them in rings, so every hem, stripe and sole gets a clean edge. Metres, X forward, Y right, Z up.
 */

/** Team colours are looked up by the material, so one mesh serves every player. The order matches Scripts/MakeLookMaterials.py. */
enum class EPaint : uint8 { Own, Jersey, Trim, Pants, Skin, Helmet, Leather };

struct FPaintJob
{
	EPaint Paint = EPaint::Own;
	FLinearColor Tint = FLinearColor::White; // the colour itself for Own and Leather, otherwise multiplies the team colour
	float Roughness = 0.85f;
	bool bNumber = false; // the jersey number may be printed here
};

/** The body parts a point on the skin moves with. */
struct FHold
{
	uint8 Bone[4] = {0, 0, 0, 0};
	float Weight[4] = {1, 0, 0, 0};
};

struct FLookVertex
{
	FVector Position;
	FVector Normal;
	FPaintJob Paint;
	FHold Hold;
	float Shade = 1; // how open to the sky it is, 1 for fully
};

struct FLookMesh
{
	TArray<FLookVertex> Vertices;
	TArray<uint32> Triangles;
};

/** Soft solids that melt into each other. */
class FClay
{
public:
	/** Melt is how far the join with what is already there is smoothed. */
	FClay& Ball(const FVector& Centre, const FVector& Radii, double Melt = 0);
	/** A rounded bar with a radius at each end. Squash flattens it along an axis. */
	FClay& Limb(const FVector& A, double RadiusA, const FVector& B, double RadiusB, double Melt = 0, const FVector& Squash = FVector::OneVector);
	/** Cuts everything below a height off. */
	FClay& Floor(double Z);
	/** From here on, everything added is also added on the other side of the body. */
	FClay& Both(bool bOn = true) { bBoth = bOn; return *this; }
	/** Fine relief such as folds in cloth, in metres outwards. */
	FClay& Relief(TFunction<double(const FVector&)> InRelief) { Fold = MoveTemp(InRelief); return *this; }

	/** Distance to the surface, negative inside. */
	double Depth(const FVector& Point) const;
	FVector Normal(const FVector& Point) const;
	/** How far a ray from inside travels before it leaves the clay. */
	double Reach(const FVector& From, const FVector& Direction, double Max) const;

private:
	struct FLump
	{
		FVector A, B, Scale;
		double RadiusA, RadiusB, Melt;
		bool bBall, bBoth;
		double Distance(const FVector& Point) const;
	};
	TArray<FLump> Lumps;
	TFunction<double(const FVector&)> Fold;
	double Bottom = -MAX_dbl;
	bool bBoth = false;
};

/** A ring of the skin: rays leave a centre and stop at the surface. */
struct FRing
{
	FVector Centre;
	double Rise = 0; // degrees the rays lean towards the end of the loft; 90 closes it
	double Grow = 0; // metres beyond the surface
};

/** The skin between the ring before and this one. */
struct FBand
{
	FRing To;
	int32 Steps;
	FPaintJob Paint;
	bool bEdge = false; // shaded by its own slope instead of the clay's, for hems and rims
};

struct FLoft
{
	FVector Ahead = FVector::ForwardVector; // where column 0 points
	FVector Side = FVector::RightVector;    // a quarter turn later
	FVector Along = FVector::UpVector;      // from the first ring to the last
	int32 Columns = 24;
	double Widen = 1;     // spreads columns evenly around flat shapes: width over depth
	double Max = 0.5;     // longest ray
	double From = 0;      // part of the way round, in degrees, for stripes
	double To = 360;
	bool bKeepSide = false; // do not cross the middle of the body
};

class FSculptor
{
public:
	explicit FSculptor(double InDetail) : Detail(InDetail) {}

	/** How the skin added from here on is held by the bones. */
	TFunction<FHold(const FVector&)> Holder;
	/** Also adds everything mirrored to the left side. The holder is asked about the mirrored point. */
	bool bMirror = false;

	void Loft(const FClay& Clay, const FLoft& Shape, const FRing& Start, TConstArrayView<FBand> Bands);
	/** A bent bar through some points, closed at both ends with this many rings. Flat is its thickness over its width, and Wide points across the width. */
	void Tube(TConstArrayView<FVector> Points, TConstArrayView<double> Radii, int32 Sides, int32 StepsPerPoint, const FPaintJob& Paint, double Flat = 1, const FVector& Wide = FVector::ZeroVector, int32 Caps = 1);
	/** Skin over part of the clay inside a closed outline of points, seen from a centre. Reaches from Inner (0 the pole, 1 the outline) outwards through the bands, whose Rise is that fraction. */
	void Fan(const FClay& Clay, const FVector& Centre, const FVector& Pole, TConstArrayView<FVector> Outline, int32 Columns, double GrowAtPole, TConstArrayView<FBand> Bands, double Inner = 0);
	/** A grid of points, one ring after another, as skin. It must be convex around its middle axis. */
	void Sheet(const TArray<FVector>& Points, int32 Columns, bool bClosed, const FPaintJob& Paint);
	/** Darkens the skin where other clay is close. */
	void Shade(TConstArrayView<const FClay*> Clays);

	bool IsFine() const { return Detail > 0.7; }
	int32 Scale(int32 Count, int32 Least) const { return FMath::Max(Least, FMath::RoundToInt(Count * Detail)); }

	FLookMesh Mesh;

private:
	struct FSheet
	{
		int32 Columns;
		TArray<FVector> Points;
		TArray<FVector> Normals;
	};
	void Add(const FSheet& Sheet, bool bClosed, const FPaintJob& Paint);
	double Detail;
};
