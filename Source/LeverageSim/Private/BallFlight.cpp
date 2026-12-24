#include "BallFlight.h"
#include "SimUnits.h"

namespace
{
	double DragCoefficient(const FBallParams& P, double SinSquared)
	{
		return FMath::Lerp(P.CdNose, P.CdBroadside, SinSquared);
	}

	double PressureArea(const FBallParams& P, double SpeedMps)
	{
		const double Area = UE_DOUBLE_PI * FMath::Square(P.DiameterM * 0.5);
		return 0.5 * P.AirDensity * SpeedMps * SpeedMps * Area;
	}
}

FBallAero BallFlight::ComputeAero(const FBallParams& P, const FVector& VelocityMps, const FVector& LongAxis)
{
	FBallAero Out;
	const double Speed = VelocityMps.Size();
	if (Speed < 0.1)
	{
		return Out;
	}

	const FVector Dir = VelocityMps / Speed;
	FVector Axis = LongAxis.GetSafeNormal();
	double CosA = FVector::DotProduct(Axis, Dir);
	if (CosA < 0.0) // both noses are the same shape
	{
		Axis = -Axis;
		CosA = -CosA;
	}

	const double QA = PressureArea(P, Speed);
	const double SinSquared = FMath::Max(0.0, 1.0 - CosA * CosA);
	const FVector AcrossFlow = Axis - Dir * CosA; // length is sin(angle of attack)

	Out.ForceN = -Dir * QA * DragCoefficient(P, SinSquared) + AcrossFlow * (2.0 * CosA * QA * P.ClMax);
	// Air pushes the nose further off line. Only spin (gyroscopic stiffness) resists it.
	Out.TorqueNm = FVector::CrossProduct(Dir, Axis) * (2.0 * CosA * QA * P.LengthM * P.CmMax);
	return Out;
}

double BallFlight::PredictCarryM(const FBallParams& P, double SpeedMps, double LaunchDeg, double WobbleDeg)
{
	constexpr double Dt = 1.0 / 240.0;
	const double Angle = FMath::DegreesToRadians(LaunchDeg);
	const double Cd = DragCoefficient(P, FMath::Square(FMath::Sin(FMath::DegreesToRadians(WobbleDeg))));

	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D Vel(SpeedMps * FMath::Cos(Angle), SpeedMps * FMath::Sin(Angle));
	for (int32 Step = 0; Step < 240 * 15; ++Step)
	{
		const double Speed = Vel.Size();
		FVector2D Accel(0.0, -SimUnits::GravityMps2);
		if (Speed > UE_DOUBLE_SMALL_NUMBER)
		{
			Accel -= Vel / Speed * (PressureArea(P, Speed) * Cd / P.MassKg);
		}
		Vel += Accel * Dt;
		Pos += Vel * Dt;
		if (Pos.Y <= 0.0 && Vel.Y < 0.0)
		{
			break;
		}
	}
	return Pos.X;
}
