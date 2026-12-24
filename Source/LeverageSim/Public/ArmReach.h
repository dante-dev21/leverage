#pragma once

#include "CoreMinimal.h"

/** Where to put the arms. Metres. */
namespace ArmReach
{
	struct FArmPose
	{
		FQuat UpperArm;
		FQuat Forearm;
	};

	/**
	 * World rotations that put the hand where asked, with the elbow pointing towards ElbowSide.
	 * ForearmM is from the elbow to the middle of a straight hand. Too far away gives a nearly straight arm.
	 */
	LEVERAGESIM_API FArmPose SolveArm(const FVector& Shoulder, const FVector& Hand, const FVector& ElbowSide, double UpperArmM, double ForearmM);
}
