#include "BrokenLink.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsProxy/JointConstraintProxy.h"

UPhysicsConstraintComponent* MakeLink(AActor* Owner, UPrimitiveComponent* Mine, const FVector& Spot)
{
	UPhysicsConstraintComponent* Link = NewObject<UPhysicsConstraintComponent>(Owner);
	Link->SetupAttachment(Mine);
	Link->RegisterComponent();
	Link->SetWorldLocation(Spot);
	Link->SetLinearXLimit(LCM_Free, 0);
	Link->SetLinearYLimit(LCM_Free, 0);
	Link->SetLinearZLimit(LCM_Free, 0);
	return Link;
}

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
