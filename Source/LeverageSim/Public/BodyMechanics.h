#pragma once

#include "CoreMinimal.h"

namespace BodyMechanics
{
	/** Most horizontal force the feet can deliver before slipping. */
	LEVERAGESIM_API double TractionLimitN(double NormalForceN, double Friction);

	/**
	 * Most horizontal force a player can push with before tipping backwards or slipping.
	 * LeanM: how far the centre of mass is ahead of the feet. ContactHeightM: height of the push.
	 * This is why the low man wins.
	 */
	LEVERAGESIM_API double MaxSustainedPushN(double MassKg, double LeanM, double ContactHeightM, double Friction);

	/** Muscle force left at a given speed. Falls to zero just past top speed. */
	LEVERAGESIM_API double DriveForceAtSpeedN(double PeakForceN, double SpeedMps, double TopSpeedMps);
}
