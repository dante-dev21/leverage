#pragma once

#include "CoreMinimal.h"

class AActor;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;

/** A new link between two parts at a place. It holds nothing yet. */
UPhysicsConstraintComponent* MakeLink(AActor* Owner, UPrimitiveComponent* Mine, const FVector& Spot);

/** Whether a link that can break has done so. Unreal's own IsBroken forgets one that broke before the last substep of a frame. */
bool HasBroken(const UPhysicsConstraintComponent& Link);
