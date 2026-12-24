#include "Look/LookMesh.h"
#include "SimUnits.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "ReferenceSkeleton.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshAttributes.h"

namespace
{
	// What the material reads from each vertex. Scripts/MakeLookMaterials.py has the other half.
	constexpr int32 UVCount = 3;
	void PackUVs(const FLookVertex& Vertex, FVector2f (&UVs)[UVCount])
	{
		UVs[0] = FVector2f(float(Vertex.Paint.Paint), Vertex.Paint.Roughness);
		UVs[1] = FVector2f(Vertex.Position.Y, Vertex.Position.Z);
		UVs[2] = FVector2f(Vertex.Position.X, Vertex.Paint.bNumber ? 1.f : 0.f);
	}

	/** Square roots keep dark colours smooth in 8 bits. The material squares them. */
	FColor PackColor(const FLookVertex& Vertex)
	{
		auto Pack = [](float Value) { return static_cast<uint8>(FMath::RoundToInt(FMath::Sqrt(FMath::Clamp(Value, 0.f, 1.f)) * 255)); };
		return FColor(Pack(Vertex.Paint.Tint.R), Pack(Vertex.Paint.Tint.G), Pack(Vertex.Paint.Tint.B), static_cast<uint8>(FMath::RoundToInt(Vertex.Shade * 255)));
	}

	FVector3f AnyTangent(const FVector& Normal)
	{
		const FVector Along = FMath::Abs(Normal.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
		return FVector3f((Along ^ Normal).GetSafeNormal());
	}

	FSkinWeightInfo PackHold(const FHold& Hold)
	{
		FSkinWeightInfo Info;
		FMemory::Memzero(Info);
		int32 Left = 255;
		int32 Heaviest = 0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			// Weights are stored in 8 bits, so round here and keep the sum exact.
			const int32 Weight = FMath::Clamp(FMath::RoundToInt(Hold.Weight[Index] * 255), 0, Left);
			Left -= Weight;
			Info.InfluenceBones[Index] = Hold.Bone[Index];
			Info.InfluenceWeights[Index] = Weight * 257;
			Heaviest = Hold.Weight[Index] > Hold.Weight[Heaviest] ? Index : Heaviest;
		}
		Info.InfluenceWeights[Heaviest] += Left * 257;
		return Info;
	}
}

USkeletalMesh* LookMesh::Skinned(TConstArrayView<FLookMesh> Levels, TConstArrayView<float> ScreenSizes, const FVector& Origin, const FReferenceSkeleton& Bones, UMaterialInterface* Material)
{
	USkeletalMesh* Mesh = NewObject<USkeletalMesh>(GetTransientPackage(), NAME_None, RF_Transient);
	Mesh->NeverStream = true;
	Mesh->SetRefSkeleton(Bones);
	Mesh->CalculateInvRefMatrices();
	Mesh->SetHasVertexColors(true);
	Mesh->GetMaterials().Add(FSkeletalMaterial(Material));
	// Room for arms and legs stretched out in any direction from the pelvis.
	Mesh->SetImportedBounds(FBoxSphereBounds(FVector(0, 0, 10), FVector(125), 125));

	Mesh->AllocateResourceForRendering();
	FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering();
	for (int32 Level = 0; Level < Levels.Num(); ++Level)
	{
		const FLookMesh& Shape = Levels[Level];
		const int32 Num = Shape.Vertices.Num();
		FSkeletalMeshLODInfo& Info = Mesh->AddLODInfo();
		Info.ScreenSize = ScreenSizes[Level];
		Info.LODHysteresis = 0.02f;
		Info.BuildSettings.bUseFullPrecisionUVs = true;

		FSkeletalMeshLODRenderData* Data = new FSkeletalMeshLODRenderData;
		RenderData->LODRenderData.Add(Data);
		FStaticMeshVertexBuffers& Buffers = Data->StaticVertexBuffers;
		Buffers.StaticMeshVertexBuffer.SetUseFullPrecisionUVs(true);
		Buffers.PositionVertexBuffer.Init(Num);
		Buffers.StaticMeshVertexBuffer.Init(Num, UVCount);
		TArray<FColor> Colors;
		TArray<FSkinWeightInfo> Weights;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const FLookVertex& Vertex = Shape.Vertices[Index];
			Buffers.PositionVertexBuffer.VertexPosition(Index) = FVector3f((Vertex.Position - Origin) * SimUnits::CmPerM);
			const FVector3f Normal(Vertex.Normal);
			const FVector3f Tangent = AnyTangent(Vertex.Normal);
			Buffers.StaticMeshVertexBuffer.SetVertexTangents(Index, Tangent, Normal ^ Tangent, Normal);
			FVector2f UVs[UVCount];
			PackUVs(Vertex, UVs);
			for (int32 Set = 0; Set < UVCount; ++Set)
			{
				Buffers.StaticMeshVertexBuffer.SetVertexUV(Index, Set, UVs[Set]);
			}
			Colors.Add(PackColor(Vertex));
			Weights.Add(PackHold(Vertex.Hold));
		}
		Buffers.ColorVertexBuffer.InitFromColorArray(Colors);
		Data->SkinWeightVertexBuffer.SetMaxBoneInfluences(4);
		Data->SkinWeightVertexBuffer = Weights;
		Data->MultiSizeIndexContainer.RebuildIndexBuffer(Num <= MAX_uint16 ? sizeof(uint16) : sizeof(uint32), Shape.Triangles);

		FSkelMeshRenderSection& Section = Data->RenderSections.AddDefaulted_GetRef();
		Section.NumTriangles = Shape.Triangles.Num() / 3;
		Section.NumVertices = Num;
		Section.MaxBoneInfluences = 4;
		for (int32 Bone = 0; Bone < Bones.GetRawBoneNum(); ++Bone)
		{
			Section.BoneMap.Add(Bone);
			Data->RequiredBones.Add(Bone);
			Data->ActiveBoneIndices.Add(Bone);
		}
		// No vertices share a place on purpose, but the engine expects the table.
		TMap<int32, TArray<int32>> None;
		Section.DuplicatedVerticesBuffer.Init(Num, None);
	}
	RenderData->NumInlinedLODs = Levels.Num();
	RenderData->NumNonOptionalLODs = Levels.Num();
	Mesh->InitResources();
	return Mesh;
}

UStaticMesh* LookMesh::Solid(const FLookMesh& Shape, UMaterialInterface* Material)
{
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	Attributes.GetVertexInstanceUVs().SetNumChannels(UVCount);
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Kit");
	TArray<FVertexInstanceID> Corners;
	for (const FLookVertex& Vertex : Shape.Vertices)
	{
		const FVertexID Point = Description.CreateVertex();
		Attributes.GetVertexPositions()[Point] = FVector3f(Vertex.Position * SimUnits::CmPerM);
		const FVertexInstanceID Corner = Description.CreateVertexInstance(Point);
		Attributes.GetVertexInstanceNormals()[Corner] = FVector3f(Vertex.Normal);
		Attributes.GetVertexInstanceTangents()[Corner] = AnyTangent(Vertex.Normal);
		Attributes.GetVertexInstanceBinormalSigns()[Corner] = 1;
		Attributes.GetVertexInstanceColors()[Corner] = FVector4f(FLinearColor::FromSRGBColor(PackColor(Vertex))); // the build turns it back
		FVector2f UVs[UVCount];
		PackUVs(Vertex, UVs);
		for (int32 Set = 0; Set < UVCount; ++Set)
		{
			Attributes.GetVertexInstanceUVs().Set(Corner, Set, UVs[Set]);
		}
		Corners.Add(Corner);
	}
	for (int32 Index = 0; Index < Shape.Triangles.Num(); Index += 3)
	{
		Description.CreateTriangle(Group, {Corners[Shape.Triangles[Index]], Corners[Shape.Triangles[Index + 1]], Corners[Shape.Triangles[Index + 2]]});
	}
	UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
	Mesh->NeverStream = true;
	FStaticMaterial Slot(Material, TEXT("Kit"));
	Slot.UVChannelData = FMeshUVChannelInfo(1.f); // only the editor fills this in, and the paint uses no textures
	Mesh->GetStaticMaterials().Add(Slot);
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bFastBuild = true;
	Params.bMarkPackageDirty = false;
	Params.bCommitMeshDescription = false;
	Mesh->BuildFromMeshDescriptions({&Description}, Params);
	return Mesh;
}
