#pragma once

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
		Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Floor->GetStaticMeshComponent()->SetWorldScale3D(FVector(200, 200, 1));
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
