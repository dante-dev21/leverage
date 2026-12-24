#include "Look/BallShape.h"

namespace
{
	const FPaintJob Leather{EPaint::Leather, FLinearColor(0.15f, 0.045f, 0.018f), 0.55f};
	const FPaintJob Seam{EPaint::Own, FLinearColor(0.05f, 0.015f, 0.008f), 0.7f};
	const FPaintJob White{EPaint::Own, FLinearColor(0.8f, 0.8f, 0.78f), 0.6f};
}

FLookMesh BallShape::Build(double LengthM, double DiameterM)
{
	FSculptor S(1);
	S.Holder = [](const FVector&) { return FHold(); };
	const double Half = LengthM * 0.5;
	const double Radius = DiameterM * 0.5;
	// Two arcs of a circle that meet in a point, blunted a little, as four sewn panels make it.
	const double Arc = (Half * Half * 1.08 + Radius * Radius) / (2 * Radius);
	auto Outline = [&](double X) { return FMath::Max(FMath::Sqrt(FMath::Max(Arc * Arc - X * X, 0.0)) - Arc + Radius, 0.0); };
	auto Skin = [&](double From, double To, int32 Steps, const FPaintJob& Paint, double Start, double End, double Lift)
	{
		constexpr int32 Columns = 32;
		TArray<FVector> Points;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			// Rings crowd together towards the tips, which are blunted over the last few millimetres.
			const double Way = double(Step) / Steps;
			const double X = FMath::Lerp(From, To, From <= -Half ? Way * Way : To >= Half ? Way * (2 - Way) : Way);
			const double Blunt = FMath::Min((Half - FMath::Abs(X)) / 0.007, 1.0);
			const double Round = FMath::Sqrt(FMath::Max(1 - FMath::Square(1 - Blunt), 0.0));
			for (int32 Column = 0; Column < Columns; ++Column)
			{
				const double Turn = FMath::DegreesToRadians(FMath::Lerp(Start, End, double(Column) / (End - Start >= 360 ? Columns : Columns - 1)));
				// The seams sit in shallow grooves a quarter turn apart.
				const double Groove = FMath::Exp(-FMath::Square(FMath::Sin(Turn * 2) / 0.09)) * 0.0011;
				const double Out = FMath::Max(Outline(X) - Groove, 0.0) * Round + Lift;
				Points.Add(FVector(X, FMath::Sin(Turn) * Out, FMath::Cos(Turn) * Out));
			}
		}
		S.Sheet(Points, Columns, End - Start >= 360, Paint);
	};
	const double Stripe = Half * 0.56;
	const double Wide = 0.026;
	Skin(-Half, -Stripe - Wide, 8, Leather, 0, 360, 0);
	Skin(-Stripe - Wide, -Stripe, 2, White, 0, 360, 0);
	Skin(-Stripe, Stripe, 12, Leather, 0, 360, 0);
	Skin(Stripe, Stripe + Wide, 2, White, 0, 360, 0);
	Skin(Stripe + Wide, Half, 8, Leather, 0, 360, 0);
	for (int32 Quarter = 0; Quarter < 4; ++Quarter)
	{
		TArray<FVector> Line;
		for (int32 Step = -6; Step <= 6; ++Step)
		{
			const double X = Step / 6.0 * Half * 0.94;
			Line.Add(FQuat(FVector::ForwardVector, Quarter * UE_DOUBLE_HALF_PI).RotateVector(FVector(X, 0, Outline(X) - 0.0007)));
		}
		S.Tube(Line, {0.0011}, 4, 1, Seam);
	}
	// Laces: one long one down the seam and eight across it.
	const double Lift = 0.0012;
	S.Tube({FVector(-0.054, 0, Outline(0.054) + Lift), FVector(0, 0, Outline(0) + Lift), FVector(0.054, 0, Outline(0.054) + Lift)}, {0.0026}, 6, 4, White, 0.7, FVector::RightVector);
	for (int32 Lace = 0; Lace < 8; ++Lace)
	{
		const double X = -0.049 + 0.014 * Lace;
		const double Top = Outline(X);
		S.Tube({FVector(X, -0.015, FMath::Sqrt(Top * Top - 0.000225) + 0.0008), FVector(X, 0, Top + Lift + 0.0016), FVector(X, 0.015, FMath::Sqrt(Top * Top - 0.000225) + 0.0008)}, {0.0024}, 6, 2, White, 0.8, FVector::ForwardVector);
	}
	return MoveTemp(S.Mesh);
}
