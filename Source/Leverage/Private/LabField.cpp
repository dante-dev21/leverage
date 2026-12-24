#include "LabField.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	FAutoConsoleCommand LabCommand(TEXT("lev.Lab"), TEXT("lev.Lab body | football"), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (const UWorld* World = LabField::RunningGame())
		{
			const bool bFootball = Args.Num() > 0 && Args[0] == TEXT("football");
			LabField::OpenLab(World, bFootball ? TEXT("LabGameMode") : TEXT("BodyLabGameMode"));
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

void LabField::Build(UWorld* World, float SunYaw)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Box = [&](const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color, bool bSolid)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
		UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Cube);
		Mesh->SetWorldScale3D(SizeCm / 100.0);
		if (!bSolid)
		{
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0, Paint))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};

	constexpr double Yard = 91.44;
	Box(FVector(0, 0, -50), FVector(400 * Yard, 400 * Yard, 100), FLinearColor(0.03f, 0.12f, 0.035f), true);
	for (int32 Line = -50; Line <= 50; Line += 5)
	{
		Box(FVector(Line * Yard, 0, 0), FVector(10, 53.3 * Yard, 4), FLinearColor(0.85f, 0.85f, 0.85f), false);
	}

	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-48, SunYaw, 0)); // spawning with a rotation would add to the light's default tilt
	Sun->GetLightComponent()->SetIntensity(8.f);
	Cast<UDirectionalLightComponent>(Sun->GetLightComponent())->SetAtmosphereSunLight(true);
	World->SpawnActor<ASkyAtmosphere>();
	ASkyLight* Sky = World->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->bRealTimeCapture = true;
	Sky->GetLightComponent()->MarkRenderStateDirty();
}
