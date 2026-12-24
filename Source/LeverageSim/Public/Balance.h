#pragma once

#include "CoreMinimal.h"

/** Where to put the feet. Metres, Z up. Treats the body as a weight on a stick that tips over its feet. */
namespace Balance
{
	/** The capture point: put the feet here and the body coasts to a stop above them. */
	LEVERAGESIM_API FVector2D CapturePoint(const FVector2D& Mass, const FVector2D& Velocity, double HeightM);

	/** The capture point some time from now, if the feet push on the ground at Pressure until then. */
	LEVERAGESIM_API FVector2D PredictCapture(const FVector2D& Capture, const FVector2D& Pressure, double HeightM, double Seconds);

	/** The centre of mass some time from now, on the same assumption. */
	LEVERAGESIM_API FVector2D PredictMass(const FVector2D& Mass, const FVector2D& Velocity, const FVector2D& Pressure, double HeightM, double Seconds);

	/** World rotations that put the ankle where asked, with the knee pointing forward. Too far away gives a nearly straight leg. */
	struct FLegPose
	{
		FQuat Thigh;
		FQuat Shank;
	};
	LEVERAGESIM_API FLegPose SolveLeg(const FVector& Hip, const FVector& Ankle, const FVector& Forward, double ThighM, double ShankM);
}
