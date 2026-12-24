#pragma once

#include "CoreMinimal.h"

/** Holding a body up on several places at once: hands, knees and feet. Newtons and metres, Z up. */
namespace Support
{
	/** A place that touches the ground and can push on it, but not pull. */
	struct FContact
	{
		FVector Arm = FVector::ZeroVector; // from the centre of mass
		double Grip = 0;                   // how far to the side it can push, as a share of how hard it presses
		double MostN = 0;                  // that it can press
		FVector ForceN = FVector::ZeroVector; // what the ground answers with
	};

	/** Shares out a push on the body, and a turn about its centre of mass, as evenly as the places allow. What they cannot do is left undone. */
	LEVERAGESIM_API void Share(TArrayView<FContact> Contacts, const FVector& ForceN, const FVector& TorqueNm);
}
