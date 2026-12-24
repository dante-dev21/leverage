#pragma once

#include "AssetCompilingManager.h"
#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

inline constexpr EAutomationTestFlags PhysicsTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

/** A real Chaos world with a flat floor, stepped at 60 Hz. */
struct FTestField
{
	UWorld* World;

	FTestField()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();

		AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
#if WITH_EDITOR
		// Right after the start the engine may still be preparing the cube, and until then it is thin air: everybody would fall through.
		UObject* const Waited[] = {Cube};
		FAssetCompilingManager::Get().FinishCompilationForObjects(Waited);
#endif
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Floor->GetStaticMeshComponent()->SetWorldScale3D(FVector(200, 200, 1));
		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, FVector(0, 0, 10), FVector(0, 0, -10), FCollisionObjectQueryParams::AllObjects))
		{
			UE_LOG(LogTemp, Error, TEXT("This test world has no floor. Do not trust what comes of it."));
		}
	}

	~FTestField()
	{
		World->EndPlay(EEndPlayReason::Quit);
		World->GetPackage()->SetDirtyFlag(false); // or the editor lists test worlds as unsaved work
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	void Step(float Seconds, TFunctionRef<void()> Each = [] {})
	{
		for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * 60); ++Frame)
		{
			World->Tick(LEVELTICK_All, 1.f / 60.f);
			++GFrameCounter;
			Each();
		}
	}
};

#endif
