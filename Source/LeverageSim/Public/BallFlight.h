#pragma once

#include "CoreMinimal.h"

// Coefficients are starting estimates to tune, not sourced measurements.
struct FBallParams
{
	double MassKg = 0.41;
	double LengthM = 0.28;
	double DiameterM = 0.17;
	double AirDensity = 1.225;
	double CdNose = 0.06;      // tight spiral
	double CdBroadside = 0.75; // tumbling
	double ClMax = 0.35;       // side force, peaks at 45 degrees
	double CmMax = 0.10;       // overturning moment, peaks at 45 degrees
};

struct FBallAero
{
	FVector ForceN = FVector::ZeroVector;
	FVector TorqueNm = FVector::ZeroVector;
};

namespace BallFlight
{
	/** Air force and torque on the ball. LongAxis is the nose-to-nose axis and may point either way. */
	LEVERAGESIM_API FBallAero ComputeAero(const FBallParams& Params, const FVector& VelocityMps, const FVector& LongAxis);

	/** Horizontal distance until the ball returns to release height, with the nose held WobbleDeg off the flight path. */
	LEVERAGESIM_API double PredictCarryM(const FBallParams& Params, double SpeedMps, double LaunchDeg, double WobbleDeg = 0.0);
}
