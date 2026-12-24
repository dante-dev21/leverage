#pragma once

#include "CoreMinimal.h"
#include "Components/SkinnedMeshComponent.h"
#include "AthleteSkin.generated.h"

/**
 * One smooth skin stretched over the athlete's rigid parts. It only watches: after physics has moved the parts, it moves
 * its bones to where they are. The shape is built in code once and shared by every athlete.
 */
UCLASS()
class UAthleteSkin : public USkinnedMeshComponent
{
	GENERATED_BODY()

public:
	UAthleteSkin();

	/** The parts to follow, in the order of BodyPlan::ESegment. */
	void Follow(TConstArrayView<TObjectPtr<UPrimitiveComponent>> InParts);
	/** Puts the shared shape on. Does nothing when nothing is ever drawn, as in the automated tests. */
	void Wear(UMaterialInterface* Material);

	virtual void RefreshBoneTransforms(FActorComponentTickFunction* TickFunction = nullptr) override;
	virtual bool AllocateTransformData() override;

private:
	void CopyPose();

	UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Parts;
};
