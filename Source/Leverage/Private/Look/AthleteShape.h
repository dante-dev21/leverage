#pragma once

#include "Look/Sculpt.h"
#include "BodyPlan.h"

/** The shape of a football player in uniform, standing as in BodyPlan. */
namespace AthleteShape
{
	/** One bone per body part, then one halfway bone per joint that turns half as far, so bent joints keep their volume. */
	inline constexpr int32 BoneCount = BodyPlan::Count * 2 - 1;
	inline int32 HalfwayBone(int32 Segment) { return BodyPlan::Count - 1 + Segment; }

	/** Detail 1 is for close up. Less detail means fewer triangles. */
	FLookMesh Build(double Detail);
}
