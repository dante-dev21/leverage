#include "Look/Sculpt.h"
#include "Async/ParallelFor.h"

namespace
{
	/** Shapes are in metres, so the crossed edges of fine details are far smaller than what Unreal takes for zero. */
	constexpr double Tiny = 1e-30;

	double Melted(double A, double B, double Melt)
	{
		if (Melt <= 0)
		{
			return FMath::Min(A, B);
		}
		const double Mix = FMath::Max(Melt - FMath::Abs(A - B), 0.0) / Melt;
		return FMath::Min(A, B) - Mix * Mix * Melt * 0.25;
	}

	FVector Mirrored(const FVector& V)
	{
		return FVector(V.X, -V.Y, V.Z);
	}

	/** A smooth curve through points. At runs from 0 to the number of spans. */
	FVector Curve(TConstArrayView<FVector> Points, double At, bool bClosed)
	{
		const int32 Num = Points.Num();
		const int32 Span = bClosed ? FMath::FloorToInt(At) : FMath::Clamp(FMath::FloorToInt(At), 0, Num - 2);
		auto Point = [&](int32 Index) { return Points[bClosed ? (Index % Num + Num) % Num : FMath::Clamp(Index, 0, Num - 1)]; };
		const FVector P0 = Point(Span - 1), P1 = Point(Span), P2 = Point(Span + 1), P3 = Point(Span + 2);
		return FMath::CubicInterp(P1, (P2 - P0) * 0.5, P2, (P3 - P1) * 0.5, At - Span);
	}
}

double FClay::FLump::Distance(const FVector& Point) const
{
	if (bBall)
	{
		const FVector Q = Point - A;
		const double Near = (Q / Scale).Size();
		const double Slope = (Q / (Scale * Scale)).Size();
		return Slope < UE_SMALL_NUMBER ? -Scale.GetMin() : Near * (Near - 1) / Slope;
	}
	const FVector P = (Point - A) / Scale;
	const FVector Axis = (B - A) / Scale;
	const double Share = FMath::Clamp((P | Axis) / FMath::Max(Axis.SizeSquared(), UE_SMALL_NUMBER), 0.0, 1.0);
	return ((P - Axis * Share).Size() - FMath::Lerp(RadiusA, RadiusB, Share)) * Scale.GetMin();
}

FClay& FClay::Ball(const FVector& Centre, const FVector& Radii, double Melt)
{
	Lumps.Add({Centre, Centre, Radii, 0, 0, Melt, true, bBoth});
	return *this;
}

FClay& FClay::Limb(const FVector& A, double RadiusA, const FVector& B, double RadiusB, double Melt, const FVector& Squash)
{
	Lumps.Add({A, B, Squash, RadiusA, RadiusB, Melt, false, bBoth});
	return *this;
}

FClay& FClay::Floor(double Z)
{
	Bottom = Z;
	return *this;
}

double FClay::Depth(const FVector& Point) const
{
	double Result = MAX_dbl;
	const FVector Other = Mirrored(Point);
	for (const FLump& Lump : Lumps)
	{
		Result = Melted(Result, Lump.Distance(Point), Result == MAX_dbl ? 0 : Lump.Melt);
		if (Lump.bBoth)
		{
			Result = Melted(Result, Lump.Distance(Other), Lump.Melt);
		}
	}
	if (Fold)
	{
		Result -= Fold(Point);
	}
	return FMath::Max(Result, Bottom - Point.Z);
}

FVector FClay::Normal(const FVector& Point) const
{
	constexpr double Step = 0.0012;
	const FVector X(Step, 0, 0), Y(0, Step, 0), Z(0, 0, Step);
	return FVector(Depth(Point + X) - Depth(Point - X), Depth(Point + Y) - Depth(Point - Y), Depth(Point + Z) - Depth(Point - Z)).GetSafeNormal(Tiny);
}

double FClay::Reach(const FVector& From, const FVector& Direction, double Max) const
{
	double Far = 0;
	for (int32 Step = 0; Step < 60 && Far < Max; ++Step)
	{
		const double Left = -Depth(From + Direction * Far);
		if (Left < 0.0001)
		{
			break;
		}
		Far += FMath::Max(Left * 0.85, 0.0003);
	}
	return FMath::Min(Far, Max);
}

void FSculptor::Add(const FSheet& Sheet, bool bClosed, const FPaintJob& Paint)
{
	const int32 Columns = Sheet.Columns;
	const int32 Rings = Sheet.Points.Num() / Columns;
	auto At = [&](int32 Ring, int32 Column) { return FMath::Clamp(Ring, 0, Rings - 1) * Columns + (bClosed ? (Column + Columns) % Columns : FMath::Clamp(Column, 0, Columns - 1)); };

	for (int32 Pass = 0; Pass < (bMirror ? 2 : 1); ++Pass)
	{
		const int32 First = Mesh.Vertices.Num();
		for (int32 Index = 0; Index < Sheet.Points.Num(); ++Index)
		{
			FLookVertex& Vertex = Mesh.Vertices.AddDefaulted_GetRef();
			Vertex.Position = Sheet.Points[Index];
			Vertex.Normal = Sheet.Normals[Index];
			if (Pass == 1)
			{
				Vertex.Position = Mirrored(Vertex.Position);
				Vertex.Normal = Mirrored(Vertex.Normal);
			}
			Vertex.Paint = Paint;
			Vertex.Hold = Holder(Vertex.Position);
		}
		auto AddTriangle = [&](uint32 A, uint32 B, uint32 C)
		{
			const FLookVertex& VA = Mesh.Vertices[A];
			const FLookVertex& VB = Mesh.Vertices[B];
			const FLookVertex& VC = Mesh.Vertices[C];
			const FVector Face = (VC.Position - VA.Position) ^ (VB.Position - VA.Position);
			if (Face.SizeSquared() > 1e-18)
			{
				const bool bTurn = (Face | (VA.Normal + VB.Normal + VC.Normal)) < 0;
				Mesh.Triangles.Append({A, bTurn ? C : B, bTurn ? B : C});
			}
		};
		for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
		{
			for (int32 Column = 0; Column < (bClosed ? Columns : Columns - 1); ++Column)
			{
				const uint32 A = First + At(Ring, Column), B = First + At(Ring, Column + 1), C = First + At(Ring + 1, Column), D = First + At(Ring + 1, Column + 1);
				AddTriangle(A, B, C);
				AddTriangle(B, D, C);
			}
		}
	}
}

void FSculptor::Sheet(const TArray<FVector>& Points, int32 Columns, bool bClosed, const FPaintJob& Paint)
{
	FSheet Result{Columns, Points, {}};
	const int32 Rings = Points.Num() / Columns;
	auto At = [&](int32 Ring, int32 Column) { return Points[FMath::Clamp(Ring, 0, Rings - 1) * Columns + (bClosed ? (Column + Columns) % Columns : FMath::Clamp(Column, 0, Columns - 1))]; };
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const int32 Ring = Index / Columns;
		const int32 Column = Index % Columns;
		const FVector Around = At(Ring, Column + 1) - At(Ring, Column - 1);
		const FVector Along = At(Ring + 1, Column) - At(Ring - 1, Column);
		FVector Middle = FVector::ZeroVector;
		FVector Next = FVector::ZeroVector;
		for (int32 Each = 0; Each < Columns; ++Each)
		{
			Middle += At(Ring, Each) / Columns;
			Next += At(Ring == 0 ? 1 : Ring - 1, Each) / Columns;
		}
		const FVector Out = Points[Index] - Middle;
		const FVector Slope = (Around ^ Along).GetSafeNormal(Tiny);
		// At a pole there is no slope, and the skin faces along the axis.
		Result.Normals.Add(Slope.IsZero() ? (Middle - Next).GetSafeNormal(Tiny) : (Slope | Out) < 0 ? -Slope : Slope);
	}
	Add(Result, bClosed, Paint);
}

void FSculptor::Loft(const FClay& Clay, const FLoft& Shape, const FRing& Start, TConstArrayView<FBand> Bands)
{
	const bool bClosed = Shape.To - Shape.From >= 360;
	const int32 Columns = Scale(Shape.Columns, bClosed ? 6 : 2);
	FRing From = Start;
	for (const FBand& Band : Bands)
	{
		const int32 Steps = Scale(Band.Steps, 1);
		FSheet Sheet;
		Sheet.Columns = Columns;
		Sheet.Points.SetNumUninitialized((Steps + 1) * Columns);
		if (!Band.bEdge)
		{
			Sheet.Normals.SetNumUninitialized(Sheet.Points.Num());
		}
		ParallelFor(Sheet.Points.Num(), [&](int32 Index)
		{
			const double Way = double(Index / Columns) / Steps;
			const double Turn = FMath::DegreesToRadians(FMath::Lerp(Shape.From, Shape.To, double(Index % Columns) / (bClosed ? Columns : Columns - 1)));
			const FVector Centre = FMath::Lerp(From.Centre, Band.To.Centre, Way);
			const double Rise = FMath::DegreesToRadians(FMath::Clamp(FMath::Lerp(From.Rise, Band.To.Rise, Way), -89.9, 89.9));
			const FVector Out = (Shape.Ahead * FMath::Cos(Turn) + Shape.Side * FMath::Sin(Turn) * Shape.Widen).GetSafeNormal(Tiny);
			const FVector Ray = Out * FMath::Cos(Rise) + Shape.Along * FMath::Sin(Rise);
			double Far = Clay.Reach(Centre, Ray, Shape.Max);
			if (Shape.bKeepSide && Centre.Y + Ray.Y * Far < 0)
			{
				Far = -Centre.Y / Ray.Y;
			}
			const FVector Point = Centre + Ray * Far;
			Sheet.Points[Index] = Point + Ray * FMath::Max(FMath::Lerp(From.Grow, Band.To.Grow, Way), -Far);
			if (!Band.bEdge)
			{
				Sheet.Normals[Index] = Clay.Normal(Point);
			}
		});
		if (Band.bEdge)
		{
			// The slope of the sheet, turned to face away from the clay or towards the end of the loft.
			const FVector Middle = FMath::Lerp(From.Centre, Band.To.Centre, 0.5);
			const FVector Reference = From.Centre.Equals(Band.To.Centre, 1e-6) && FMath::IsNearlyEqual(From.Rise, Band.To.Rise) ? Shape.Along * (Band.To.Grow < From.Grow ? 1 : -1) : FVector::ZeroVector;
			Sheet.Normals.SetNumUninitialized(Sheet.Points.Num());
			for (int32 Index = 0; Index < Sheet.Points.Num(); ++Index)
			{
				const int32 Ring = Index / Columns;
				const int32 Column = Index % Columns;
				auto At = [&](int32 R, int32 C) { return Sheet.Points[FMath::Clamp(R, 0, Steps) * Columns + (bClosed ? (C + Columns) % Columns : FMath::Clamp(C, 0, Columns - 1))]; };
				const FVector Slope = ((At(Ring, Column + 1) - At(Ring, Column - 1)) ^ (At(Ring + 1, Column) - At(Ring - 1, Column))).GetSafeNormal(Tiny);
				const FVector Facing = Reference.IsZero() ? Sheet.Points[Index] - Middle : Reference;
				Sheet.Normals[Index] = (Slope | Facing) < 0 ? -Slope : Slope;
			}
		}
		Add(Sheet, bClosed, Band.Paint);
		From = Band.To;
	}
}

void FSculptor::Tube(TConstArrayView<FVector> Points, TConstArrayView<double> Radii, int32 Sides, int32 StepsPerPoint, const FPaintJob& Paint, double Flat, const FVector& Wide, int32 Caps)
{
	const int32 Columns = Scale(Sides, 4);
	const int32 Spans = Points.Num() - 1;
	const int32 Steps = Scale(StepsPerPoint, 1) * Spans;
	FSheet Sheet;
	Sheet.Columns = Columns;
	FVector Side = Wide.IsZero() ? FVector(0.31, 0.17, 0.93) : Wide;
	for (int32 Ring = -Caps; Ring <= Steps + Caps; ++Ring)
	{
		const double At = double(FMath::Clamp(Ring, 0, Steps)) / Steps * Spans;
		const FVector Centre = Curve(Points, At, false);
		const FVector Ahead = (Curve(Points, FMath::Min(At + 0.05, double(Spans)), false) - Curve(Points, FMath::Max(At - 0.05, 0.0), false)).GetSafeNormal(Tiny);
		Side = (Side - Ahead * (Side | Ahead)).GetSafeNormal(Tiny);
		const FVector Up = Ahead ^ Side;
		const int32 Span = FMath::Clamp(FMath::FloorToInt(At), 0, Spans - 1);
		const double Radius = Radii.Num() == 1 ? Radii[0] : FMath::Lerp(Radii[Span], Radii[Span + 1], At - Span);
		const int32 Past = Ring < 0 ? Ring : FMath::Max(Ring - Steps, 0);
		const double Bow = FMath::DegreesToRadians(FMath::Abs(Past) * 90.0 / Caps);
		const FVector End = Ahead * (FMath::Sign(Past) * FMath::Sin(Bow) * Radius * FMath::Min(Flat, 1.0));
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			const double Turn = UE_DOUBLE_TWO_PI * Column / Columns;
			const FVector Out = Side * FMath::Cos(Turn) + Up * (FMath::Sin(Turn) * Flat);
			Sheet.Points.Add(Centre + End + Out * (Radius * FMath::Cos(Bow)));
			const FVector Round = (Side * FMath::Cos(Turn) * Flat + Up * FMath::Sin(Turn)).GetSafeNormal(Tiny);
			Sheet.Normals.Add((Round * FMath::Cos(Bow) + Ahead * (FMath::Sign(Past) * FMath::Sin(Bow))).GetSafeNormal(Tiny));
		}
	}
	Add(Sheet, true, Paint);
}

void FSculptor::Fan(const FClay& Clay, const FVector& Centre, const FVector& Pole, TConstArrayView<FVector> Outline, int32 InColumns, double GrowAtPole, TConstArrayView<FBand> Bands, double Inner)
{
	const int32 Columns = Scale(InColumns, 8);
	const FVector Middle = Pole.GetSafeNormal(Tiny);
	double From = Inner;
	double Grow = GrowAtPole;
	for (const FBand& Band : Bands)
	{
		const int32 Steps = Scale(Band.Steps, 1);
		FSheet Sheet;
		Sheet.Columns = Columns;
		Sheet.Points.SetNumUninitialized((Steps + 1) * Columns);
		Sheet.Normals.SetNumUninitialized(Sheet.Points.Num());
		ParallelFor(Sheet.Points.Num(), [&](int32 Index)
		{
			const double Way = double(Index / Columns) / Steps;
			const FVector Edge = (Curve(Outline, double(Index % Columns) / Columns * Outline.Num(), true) - Centre).GetSafeNormal(Tiny);
			const FVector Axis = (Middle ^ Edge).GetSafeNormal(Tiny);
			const double Angle = FMath::Acos(FMath::Clamp(Middle | Edge, -1.0, 1.0)) * FMath::Lerp(From, Band.To.Rise, Way);
			const FVector Ray = FQuat(Axis, Angle).RotateVector(Middle);
			const FVector Point = Centre + Ray * Clay.Reach(Centre, Ray, 0.5);
			Sheet.Points[Index] = Point + Ray * FMath::Lerp(Grow, Band.To.Grow, Way);
			// A rim faces away from the pole, or into the opening when it curls in.
			const FVector Outward = (Axis ^ Ray).GetSafeNormal(Tiny);
			Sheet.Normals[Index] = Band.bEdge ? (Band.To.Grow < Grow - 0.002 && FMath::IsNearlyEqual(From, Band.To.Rise, 0.03) ? Outward : -Ray) : Clay.Normal(Point);
		});
		Add(Sheet, true, Band.Paint);
		From = Band.To.Rise;
		Grow = Band.To.Grow;
	}
}

void FSculptor::Shade(TConstArrayView<const FClay*> Clays)
{
	constexpr double Reaches[] = {0.012, 0.035, 0.08};
	ParallelFor(Mesh.Vertices.Num(), [&](int32 Index)
	{
		FLookVertex& Vertex = Mesh.Vertices[Index];
		double Blocked = 0;
		for (const double Far : Reaches)
		{
			const FVector Probe = Vertex.Position + Vertex.Normal * Far;
			double Open = Far;
			for (const FClay* Clay : Clays)
			{
				Open = FMath::Min(Open, Clay->Depth(Probe));
			}
			Blocked += FMath::Clamp((Far - Open) / Far, 0.0, 1.0) / UE_ARRAY_COUNT(Reaches);
		}
		Vertex.Shade = FMath::Clamp(1 - 0.8 * Blocked, 0.15, 1.0);
	});
}
