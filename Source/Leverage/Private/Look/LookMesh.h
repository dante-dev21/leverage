#pragma once

#include "Look/Sculpt.h"

struct FReferenceSkeleton;
class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;

/** Turns shapes made in code into meshes the engine can draw, in the editor and in a packaged game alike. */
namespace LookMesh
{
	/** One mesh with a level of detail per shape. Origin is the point of the shape, in metres, that ends up at the component. */
	USkeletalMesh* Skinned(TConstArrayView<FLookMesh> Levels, TConstArrayView<float> ScreenSizes, const FVector& Origin, const FReferenceSkeleton& Bones, UMaterialInterface* Material);
	UStaticMesh* Solid(const FLookMesh& Shape, UMaterialInterface* Material);
}
