#include "BodyLabGameMode.h"
#include "Athlete.h"
#include "LabField.h"
#include "LabHud.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr float ShoveNs = 60.f;      // takes a step or two to catch
	constexpr float HardShoveNs = 200.f; // too much for anyone

	ABodyLabGameMode* FindLab()
	{
		const UWorld* World = LabField::RunningGame();
		ABodyLabGameMode* Lab = World ? World->GetAuthGameMode<ABodyLabGameMode>() : nullptr;
		UE_CLOG(!Lab, LogTemp, Display, TEXT("This only works in the body lab. Open it with: lev.Lab body"));
		return Lab;
	}

	FAutoConsoleCommand ShoveCommand(TEXT("lev.Shove"), TEXT("lev.Shove <newton seconds> <direction in degrees, 0 pushes forward>"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			const ABodyLabGameMode* Lab = FindLab();
			if (Lab && Lab->GetAthlete())
			{
				const float Impulse = Args.Num() > 0 ? FCString::Atof(*Args[0]) : ShoveNs;
				const float Yaw = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
				Lab->GetAthlete()->Shove(FRotator(0, Yaw, 0).Vector(), Impulse);
			}
		}));

	FAutoConsoleCommand ResetCommand(TEXT("lev.Reset"), TEXT("Stands a fresh athlete up."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>&)
		{
			if (ABodyLabGameMode* Lab = FindLab())
			{
				Lab->ResetAthlete();
			}
		}));
}

ABodyLabGameMode::ABodyLabGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ALabHud::StaticClass();
}

void ABodyLabGameMode::BeginPlay()
{
	Super::BeginPlay();
	LabField::Build(GetWorld(), 215.f); // light the athlete from the front
	ResetAthlete();
}

void ABodyLabGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	const FVector Eye(240, 150, 150);
	const FRotator View = (FVector(0, 0, 95) - Eye).Rotation();
	ADefaultPawn* Camera = GetWorld()->SpawnActor<ADefaultPawn>(Eye, View);
	Camera->SetActorEnableCollision(false);
	NewPlayer->Possess(Camera);
	NewPlayer->SetControlRotation(View);
}

void ABodyLabGameMode::ResetAthlete()
{
	if (Athlete)
	{
		Athlete->Destroy();
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Athlete = GetWorld()->SpawnActor<AAthlete>(FVector(0, 0, 102.5), FRotator::ZeroRotator, Params);
}

void ABodyLabGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Athlete)
	{
		return;
	}
	const float Impulse = PC->IsInputKeyDown(EKeys::LeftShift) ? HardShoveNs : ShoveNs;
	const TPair<FKey, FVector> Shoves[] = {
		{EKeys::Up, FVector::ForwardVector}, {EKeys::Down, FVector::BackwardVector},
		{EKeys::Right, FVector::RightVector}, {EKeys::Left, FVector::LeftVector}};
	for (const TPair<FKey, FVector>& Shove : Shoves)
	{
		if (PC->WasInputKeyJustPressed(Shove.Key))
		{
			Athlete->Shove(Shove.Value, Impulse);
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		ResetAthlete();
	}
	if (PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		LabField::OpenLab(this, TEXT("LabGameMode"));
		return;
	}
	const FVector2D Off = Athlete->BalanceError() * 100;
	ALabHud::Show(PC, FString::Printf(TEXT("%s    balance %+.0f cm forward, %+.0f cm right    %d steps    %.0f fps"), !Athlete->IsUp() ? TEXT("FALLEN") : Athlete->IsStepping() ? TEXT("STEPPING") : TEXT("STANDING"), Off.X, Off.Y, Athlete->StepsTaken(), 1.f / FMath::Max(DeltaSeconds, 0.001f)),
		Athlete->IsUp() ? FLinearColor::Green : FLinearColor(1.f, 0.45f, 0.1f),
		TEXT("Arrows: shove   Shift+arrows: shove hard   R: stand up again   WASD + mouse: camera   Tab: football lab"));
}
