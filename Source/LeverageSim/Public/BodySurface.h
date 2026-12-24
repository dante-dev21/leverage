#pragma once

#include "BodyPlan.h"

namespace BodyPlan
{
	/** The place on a part's skin nearest to a point. Metres, in the part's own space. */
	struct FSkinSpot
	{
		FVector Spot;
		FVector Normal;   // away from the part
		double DistanceM; // of the point from the skin, negative inside
		bool bPastEnd;    // the point lies beyond one of the open ends
	};

	/**
	 * Every part counts as a tube with rounded corners, open at both ends. Something that slides along it feels no ledge where the
	 * next part begins. Past an end the nearest place is on the rim, and the way off is straight on.
	 */
	LEVERAGESIM_API FSkinSpot NearestSkin(const FSegmentPlan& Part, const FVector& Point);
}
