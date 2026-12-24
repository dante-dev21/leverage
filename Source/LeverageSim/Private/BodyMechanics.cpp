#include "BodyMechanics.h"
#include "SimUnits.h"

double BodyMechanics::TractionLimitN(double NormalForceN, double Friction)
{
	return FMath::Max(0.0, NormalForceN) * Friction;
}

double BodyMechanics::MaxSustainedPushN(double MassKg, double LeanM, double ContactHeightM, double Friction)
{
	const double Weight = MassKg * SimUnits::GravityMps2;
	const double Tipping = Weight * FMath::Max(0.0, LeanM) / FMath::Max(0.1, ContactHeightM);
	return FMath::Min(Tipping, TractionLimitN(Weight, Friction));
}

double BodyMechanics::DriveForceAtSpeedN(double PeakForceN, double SpeedMps, double TopSpeedMps)
{
	const double Limit = FMath::Max(0.1, TopSpeedMps) * 1.05;
	return PeakForceN * FMath::Clamp(1.0 - SpeedMps / Limit, 0.0, 1.0);
}
