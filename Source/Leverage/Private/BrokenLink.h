#pragma once

class UPhysicsConstraintComponent;

/** Whether a link that can break has done so. Unreal's own IsBroken forgets one that broke before the last substep of a frame. */
bool HasBroken(const UPhysicsConstraintComponent& Link);
