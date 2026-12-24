#include "LabGameMode.h"
#include "Football.h"
#include "FootballPlayer.h"
#include "LabField.h"
#include "LabHud.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

ALabGameMode::ALabGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr; // the lab spawns its own players
	HUDClass = ALabHud::StaticClass();
}

void ALabGameMode::BeginPlay()
{
	Super::BeginPlay();
	LabField::Build(GetWorld());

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
	if (PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		LabField::OpenLab(this, TEXT("OneOnOneGameMode"));
		return;
	}
	const TCHAR* Stance = Runner->GetStance() == EStance::OnFeet ? TEXT("ON FEET") : Runner->GetStance() == EStance::Down ? TEXT("DOWN") : TEXT("GETTING UP");
	ALabHud::Show(PC, FString::Printf(TEXT("%s    %.1f m/s    %s"), Stance, Runner->GetBody()->GetPhysicsLinearVelocity().Size2D() / 100.0, Runner->GetBall() ? TEXT("has ball") : TEXT("no ball")),
		Runner->GetStance() == EStance::OnFeet ? FLinearColor::Green : FLinearColor(1.f, 0.45f, 0.1f),
		Runner->GetBall() ? TEXT("WASD: run   Ctrl: get low   Space: throw   R: reset   Tab: one on one") : TEXT("WASD: run   Ctrl: get low   Left mouse: wrap   R: reset   Tab: one on one"));
}
