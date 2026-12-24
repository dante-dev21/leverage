#pragma once

#include "CoreMinimal.h"

/**
 * One rigid part of the body and the joint that connects it to its parent.
 * Metres, for a 1.88 m athlete standing at the origin. X is forward, Y is right, Z is up.
 * Bending is rotation about +Y: positive bends a knee, points the toes and leans the trunk forward.
 */
struct FSegmentPlan
{
	const TCHAR* Name;
	int32 Parent;        // INDEX_NONE for the pelvis
	double MassFraction; // of body mass
	bool bBox;           // otherwise a capsule along Z
	FVector Centre;
	FVector Size;
	FVector Joint;
	double BendMinDeg;
	double BendMaxDeg;
	double SideDeg;
	double TurnDeg;
	double StrengthNm;    // most torque the muscles can produce
	double StiffnessNm;   // torque per radian away from the target pose
};

namespace BodyPlan
{
	enum ESegment : int32
	{
		Pelvis, Abdomen, Chest, Head,
		UpperArmL, ForearmL, HandL, UpperArmR, ForearmR, HandR,
		ThighL, ShankL, FootL, ThighR, ShankR, FootR,
		Count
	};

	/**
	 * Mass fractions follow the commonly used adult male segment data (de Leva, 1996).
	 * Sizes, joint ranges and strengths are estimates to tune.
	 */
	LEVERAGESIM_API TConstArrayView<FSegmentPlan> Segments();
}
