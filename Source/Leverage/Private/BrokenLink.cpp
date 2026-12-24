#include "BrokenLink.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsProxy/JointConstraintProxy.h"

bool HasBroken(const UPhysicsConstraintComponent& Link)
{
	// Ask the solver. It is idle while the game thinks.
	const FPhysicsConstraintHandle& Handle = Link.ConstraintInstance.GetPhysicsConstraintRef();
	if (!Handle.IsValid())
	{
		return true;
	}
	const Chaos::FPBDJointConstraintHandle* Joint = Handle.Constraint->GetProxy<Chaos::FJointConstraintPhysicsProxy>()->GetHandle();
	return Joint && !Joint->IsConstraintEnabled();
}
