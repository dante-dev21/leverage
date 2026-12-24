#include "Look/AthleteSkin.h"
#include "Look/AthleteShape.h"
#include "Look/LookMesh.h"
#include "SimUnits.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "ReferenceSkeleton.h"

using namespace BodyPlan;

namespace
{
	/** The bones in the pose the shape was made in, relative to the pelvis. */
	FReferenceSkeleton RestBones()
	{
		FReferenceSkeleton Skeleton;
		FReferenceSkeletonModifier Modifier(Skeleton, nullptr);
		const TConstArrayView<FSegmentPlan> Plan = Segments();
		auto Add = [&](const FString& Name, const FVector& Place)
		{
			Modifier.Add(FMeshBoneInfo(*Name, Name, Skeleton.GetRawBoneNum() == 0 ? INDEX_NONE : 0), FTransform((Place - Plan[Pelvis].Centre) * SimUnits::CmPerM));
		};
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Add(Plan[Index].Name, Plan[Index].Centre);
		}
		for (int32 Index = 1; Index < Count; ++Index)
		{
			Add(FString(Plan[Index].Name) + TEXT("Halfway"), Plan[Index].Joint);
		}
		return Skeleton;
	}

	USkeletalMesh* SharedShape(UMaterialInterface* Material)
	{
		static USkeletalMesh* Shape = nullptr;
		if (!Shape)
		{
			const double Began = FPlatformTime::Seconds();
			// Close up, across the field, and as a figure in the distance.
			const FLookMesh Levels[] = {AthleteShape::Build(1), AthleteShape::Build(0.55), AthleteShape::Build(0.3)};
			const float ScreenSizes[] = {1.f, 0.3f, 0.12f};
			const FVector Pelvis0 = Segments()[Pelvis].Centre;
			Shape = LookMesh::Skinned(Levels, ScreenSizes, Pelvis0, RestBones(), Material);
			Shape->AddToRoot(); // shared for as long as the game runs
			UE_LOG(LogTemp, Log, TEXT("Athlete shape: %d, %d and %d triangles, built in %.0f ms"), Levels[0].Triangles.Num() / 3, Levels[1].Triangles.Num() / 3, Levels[2].Triangles.Num() / 3, (FPlatformTime::Seconds() - Began) * 1000);
		}
		return Shape;
	}
}

UAthleteSkin::UAthleteSkin()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics; // the parts have moved by then
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UAthleteSkin::Follow(TConstArrayView<TObjectPtr<UPrimitiveComponent>> InParts)
{
	Parts = InParts;
}

void UAthleteSkin::Wear(UMaterialInterface* Material)
{
	if (FApp::CanEverRender())
	{
		SetSkinnedAssetAndUpdate(SharedShape(Material));
	}
	else
	{
		SetComponentTickEnabled(false);
	}
}

void UAthleteSkin::CopyPose()
{
	TArray<FTransform>& Bones = GetEditableComponentSpaceTransforms();
	if (Bones.Num() != AthleteShape::BoneCount || Parts.Num() != Count)
	{
		return;
	}
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FTransform Here = GetComponentTransform();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Bones[Index] = Parts[Index]->GetComponentTransform().GetRelativeTransform(Here);
	}
	for (int32 Index = 1; Index < Count; ++Index)
	{
		const FTransform& Child = Bones[Index];
		const FTransform& Parent = Bones[Plan[Index].Parent];
		const FVector FromChild = Child.TransformPosition((Plan[Index].Joint - Plan[Index].Centre) * SimUnits::CmPerM);
		const FVector FromParent = Parent.TransformPosition((Plan[Index].Joint - Plan[Plan[Index].Parent].Centre) * SimUnits::CmPerM);
		Bones[AthleteShape::HalfwayBone(Index)] = FTransform(FQuat::Slerp(Parent.GetRotation(), Child.GetRotation(), 0.5), (FromChild + FromParent) * 0.5);
	}
	bNeedToFlipSpaceBaseBuffers = true;
	FinalizeBoneTransform();
}

void UAthleteSkin::RefreshBoneTransforms(FActorComponentTickFunction*)
{
	if (GetSkinnedAsset() && GetNumComponentSpaceTransforms() > 0)
	{
		CopyPose();
		MarkRenderDynamicDataDirty();
	}
}

bool UAthleteSkin::AllocateTransformData()
{
	if (Super::AllocateTransformData())
	{
		CopyPose();
		return true;
	}
	return false;
}
