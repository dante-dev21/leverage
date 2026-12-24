#include "LabGameMode.h"
#include "Football.h"
#include "FootballPlayer.h"
#include "Components/CapsuleComponent.h"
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
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

ALabGameMode::ALabGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr; // the lab spawns its own players
}

void ALabGameMode::BeginPlay()
{
	Super::BeginPlay();
	BuildField();

	FAthleteProfile Corner;
	Corner.MassKg = 85.f;
	Corner.TopSpeedMps = 9.2f;
	FAthleteProfile Linebacker;
	Linebacker.MassKg = 108.f;
	Linebacker.TopSpeedMps = 8.2f;
	Linebacker.GripForceN = 2400.f;
	FAthleteProfile Tackle;
	Tackle.MassKg = 140.f;
	Tackle.TopSpeedMps = 6.8f;
	Tackle.DriveForceN = 1250.f;
	Tackle.BalanceTorqueNm = 550.f;

	const FLinearColor Away(0.7f, 0.12f, 0.1f);
	Defenders = {
		SpawnPlayer(FVector(1400, 700, 110), 180, Corner, Away),
		SpawnPlayer(FVector(1100, -250, 110), 180, Linebacker, Away),
		SpawnPlayer(FVector(500, 100, 110), 180, Tackle, Away)};
}

void ALabGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	FAthleteProfile Back;
	Back.MassKg = 98.f;
	Back.TopSpeedMps = 9.f;
	Runner = SpawnPlayer(FVector(-1200, 0, 110), 0, Back, FLinearColor(0.05f, 0.2f, 0.65f));
	if (Runner)
	{
		NewPlayer->Possess(Runner);
		Runner->TakeBall(GetWorld()->SpawnActor<AFootball>(FVector(-1200, 0, 300), FRotator::ZeroRotator));
	}
}

AFootballPlayer* ALabGameMode::SpawnPlayer(const FVector& Location, float Yaw, const FAthleteProfile& Profile, const FLinearColor& Jersey)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFootballPlayer* Player = GetWorld()->SpawnActor<AFootballPlayer>(Location, FRotator(0, Yaw, 0), Params);
	if (Player)
	{
		Player->SetProfile(Profile, Jersey);
	}
	return Player;
}

void ALabGameMode::BuildField()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Box = [&](const FVector& Centre, const FVector& SizeCm, const FLinearColor& Color, bool bSolid)
	{
		AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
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

	ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>();
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->SetActorRotation(FRotator(-48, 35, 0)); // spawning with a rotation would add to the light's default tilt
	Sun->GetLightComponent()->SetIntensity(8.f);
	Cast<UDirectionalLightComponent>(Sun->GetLightComponent())->SetAtmosphereSunLight(true);
	GetWorld()->SpawnActor<ASkyAtmosphere>();
	ASkyLight* Sky = GetWorld()->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->bRealTimeCapture = true;
	Sky->GetLightComponent()->MarkRenderStateDirty();
}

void ALabGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Runner || !PC)
	{
		return;
	}

	for (AFootballPlayer* Defender : Defenders)
	{
		if (!Defender)
		{
			continue;
		}
		const FVector To = Runner->GetActorLocation() - Defender->GetActorLocation();
		const FVector Lead = Runner->GetBody()->GetPhysicsLinearVelocity() * FMath::Min(To.Size() / 1000.0, 0.6);
		const bool bChase = Runner->GetStance() == EStance::OnFeet && To.Size() < 1500;
		Defender->Intent.Move = bChase ? (To + Lead).GetSafeNormal2D() : FVector::ZeroVector;
		Defender->Intent.PadLevel = To.Size() < 300 ? 0.7f : 0.f;
		Defender->Intent.bWrap = bChase && To.Size() < 150;
	}

	if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		PC->ConsoleCommand(TEXT("RestartLevel"));
	}
	if (GEngine)
	{
		const TCHAR* Stance = Runner->GetStance() == EStance::OnFeet ? TEXT("on feet") : Runner->GetStance() == EStance::Down ? TEXT("DOWN") : TEXT("getting up");
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White, FString::Printf(TEXT("%.1f m/s  %s  %s"),
			Runner->GetBody()->GetPhysicsLinearVelocity().Size2D() / 100.0, Stance, Runner->GetBall() ? TEXT("has ball") : TEXT("no ball")));
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor::Silver, TEXT("WASD run | Ctrl get low | LMB wrap | Space throw | R reset"));
	}
}
