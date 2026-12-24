#pragma once

#include "BodyPlan.h"

/** Left and right parts by side, 0 for left and 1 for right. Shared by the files that make up AAthlete. */
namespace AthleteParts
{
	inline constexpr BodyPlan::ESegment Thighs[2] = {BodyPlan::ThighL, BodyPlan::ThighR};
	inline constexpr BodyPlan::ESegment Shanks[2] = {BodyPlan::ShankL, BodyPlan::ShankR};
	inline constexpr BodyPlan::ESegment Feet[2] = {BodyPlan::FootL, BodyPlan::FootR};
	inline constexpr BodyPlan::ESegment UpperArms[2] = {BodyPlan::UpperArmL, BodyPlan::UpperArmR};
	inline constexpr BodyPlan::ESegment Forearms[2] = {BodyPlan::ForearmL, BodyPlan::ForearmR};
	inline constexpr BodyPlan::ESegment Hands[2] = {BodyPlan::HandL, BodyPlan::HandR};
	inline constexpr double Outward[2] = {-1, 1}; // away from the body, along the right axis
	inline constexpr double AbdomenShare = 0.4; // of a turn of the trunk. The chest does the rest
}
