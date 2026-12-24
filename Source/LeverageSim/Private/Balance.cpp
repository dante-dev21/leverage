#include "Balance.h"
#include "SimUnits.h"

namespace
{
	double TipRate(double HeightM)
	{
		return FMath::Sqrt(SimUnits::GravityMps2 / FMath::Max(0.3, HeightM));
	}
}

FVector2D Balance::CapturePoint(const FVector2D& Mass, const FVector2D& Velocity, double HeightM)
{
	return Mass + Velocity / TipRate(HeightM);
}

FVector2D Balance::PredictCapture(const FVector2D& Capture, const FVector2D& Pressure, double HeightM, double Seconds)
{
	return Pressure + (Capture - Pressure) * FMath::Exp(TipRate(HeightM) * Seconds);
}

FVector2D Balance::PredictMass(const FVector2D& Mass, const FVector2D& Velocity, const FVector2D& Pressure, double HeightM, double Seconds)
{
	const double Rate = TipRate(HeightM);
	return Pressure + (Mass - Pressure) * FMath::Cosh(Rate * Seconds) + Velocity * (FMath::Sinh(Rate * Seconds) / Rate);
}

Balance::FLegPose Balance::SolveLeg(const FVector& Hip, const FVector& Ankle, const FVector& Forward, double ThighM, double ShankM)
{
	const FVector Down = (Ankle - Hip).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	const double Shortest = FMath::Abs(ThighM - ShankM) + 0.15;
	const double Length = FMath::Clamp(FVector::Dist(Hip, Ankle), Shortest, ThighM + ShankM - 0.002);
	const FVector KneeSide = (Forward - Down * FVector::DotProduct(Forward, Down)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);

	const double CosHip = FMath::Clamp((ThighM * ThighM + Length * Length - ShankM * ShankM) / (2 * ThighM * Length), -1.0, 1.0);
	const FVector Knee = Hip + Down * (ThighM * CosHip) + KneeSide * (ThighM * FMath::Sqrt(1 - CosHip * CosHip));
	const FVector Foot = Hip + Down * Length;

	// Both bones share one sideways axis, so the knee only has to bend like a hinge.
	const FVector Side = FVector::CrossProduct(-Down, KneeSide);
	return {FRotationMatrix::MakeFromYZ(Side, Hip - Knee).ToQuat(), FRotationMatrix::MakeFromYZ(Side, Knee - Foot).ToQuat()};
}
