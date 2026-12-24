#include "LabField.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	FAutoConsoleCommand LabCommand(TEXT("lev.Lab"), TEXT("lev.Lab game | body | football | block"), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (const UWorld* World = LabField::RunningGame())
		{
			const FString Name = Args.Num() > 0 ? Args[0] : FString();
			LabField::OpenLab(World, Name == TEXT("football") ? TEXT("LabGameMode") : Name == TEXT("body") ? TEXT("BodyLabGameMode") : Name == TEXT("block") ? TEXT("BlockLabGameMode") : TEXT("OneOnOneGameMode"));
		}
	}));
}

UWorld* LabField::RunningGame()
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.World() && Context.World()->IsGameWorld())
		{
			return Context.World();
		}
	}
	return nullptr;
}

void LabField::OpenLab(const UObject* Context, const TCHAR* GameModeName)
{
	UGameplayStatics::OpenLevel(Context, TEXT("/Engine/Maps/Entry"), true, FString::Printf(TEXT("game=/Script/Leverage.%s"), GameModeName));
}

static UStaticMeshComponent* PlaceBox(UWorld* World, const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color, bool bSolid)
{
	AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
	UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Mesh->SetWorldScale3D(SizeCm / 100.0);
	if (!bSolid)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0, Paint))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Mesh;
}

void LabField::AddBox(UWorld* World, const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color, bool bSolid)
{
	PlaceBox(World, Centre, SizeCm, Color, bSolid);
}

void LabField::Build(UWorld* World, float SunYaw)
{
	constexpr double Yard = 91.44;
	const FLinearColor Green(0.045f, 0.1f, 0.02f);
	// Grass, lines and numbers are all painted by one material, which knows the size of a football field.
	UMaterialInterface* Grass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Look/M_Field.M_Field"));
	auto Lawn = [&](double Top, double Size, bool bSolid)
	{
		if (UStaticMeshComponent* Ground = PlaceBox(World, FVector(0, 0, Top - 50), FVector(Size, Size, 100), Green, bSolid); Grass)
		{
			Ground->SetMaterial(0, Grass);
		}
	};
	Lawn(0, 400 * Yard, true);
	// Open country around it, so that the field does not end in the sky.
	Lawn(-10, 6000 * Yard, false);

	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-48, SunYaw, 0)); // spawning with a rotation would add to the light's default tilt
	Sun->GetLightComponent()->SetIntensity(9.f);
	Sun->GetLightComponent()->SetLightColor(FLinearColor(1.f, 0.95f, 0.87f));
	Cast<UDirectionalLightComponent>(Sun->GetLightComponent())->SetAtmosphereSunLight(true);
	World->SpawnActor<ASkyAtmosphere>();
	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->bRealTimeCapture = true;
	Sky->GetLightComponent()->SetIntensity(2.2f);
	Sky->GetLightComponent()->LowerHemisphereColor = FLinearColor(0.16f, 0.24f, 0.09f); // light thrown up by the grass
	Sky->GetLightComponent()->MarkRenderStateDirty();

	// A fixed exposure for a sunny day, so that the picture does not brighten and darken as the camera turns.
	APostProcessVolume* Lens = World->SpawnActor<APostProcessVolume>();
	Lens->bUnbound = true;
	Lens->Settings.bOverride_AutoExposureMethod = true;
	Lens->Settings.AutoExposureMethod = AEM_Manual;
	Lens->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Lens->Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Lens->Settings.bOverride_AutoExposureBias = true;
	Lens->Settings.AutoExposureBias = -0.45f;
}
