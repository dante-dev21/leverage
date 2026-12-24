#include "OneOnOneGameMode.h"
#include "Athlete.h"
#include "ChaseCamera.h"
#include "HumanControl.h"
#include "LabField.h"
#include "OneOnOneReferee.h"
#include "SimUnits.h"
#include "Show/MatchHud.h"
#include "Show/MatchShow.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr int32 You = 0;

	TAutoConsoleVariable<bool> CVarWatch(TEXT("lev.Watch"), false, TEXT("Let the computer play both sides of one on one."));

	void PaintLane(UWorld* World)
	{
		using namespace OneOnOne;
		const FLinearColor White(0.9f, 0.9f, 0.9f);
		const FLinearColor Gold(0.9f, 0.55f, 0.03f);
		constexpr double EndZoneM = 5;
		constexpr double GoldCm = 60;
		const double Length = LaneLengthM * SimUnits::CmPerM;
		const double Back = BackLineM * SimUnits::CmPerM;
		const double Line = LineWidthM * SimUnits::CmPerM;
		const double Width = LaneHalfWidthM * 2 * SimUnits::CmPerM;
		const double EndZone = EndZoneM * SimUnits::CmPerM;
		for (const double Side : {-0.5, 0.5})
		{
			LabField::AddBox(World, FVector((Back + Length + EndZone) * 0.5, Side * Width, 0), FVector(Length + EndZone - Back, Line, 5), White);
		}
		LabField::AddBox(World, FVector(Back, 0, 0), FVector(Line, Width, 5), White);
		// The ball scores as soon as it reaches the gold.
		LabField::AddBox(World, FVector(Length + GoldCm * 0.5, 0, 0), FVector(GoldCm, Width, 6), Gold);
		LabField::AddBox(World, FVector(Length + EndZone * 0.5, 0, 0), FVector(EndZone, Width, 2), FLinearColor(0.03f, 0.1f, 0.3f));
	}
}

AOneOnOneGameMode::AOneOnOneGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = AMatchHud::StaticClass();
}

void AOneOnOneGameMode::BeginPlay()
{
	Super::BeginPlay();
	LabField::Build(GetWorld());
	PaintLane(GetWorld());
	Camera = GetWorld()->SpawnActor<AChaseCamera>();
	Referee = GetWorld()->SpawnActor<AOneOnOneReferee>();
	Show = GetWorld()->SpawnActor<AMatchShow>();
	Show->Watch(Referee, Camera);
	StartMatch();
	if (Referee->HumanSide != INDEX_NONE)
	{
		// The first carry waits until the first page has been read.
		bWelcome = true;
		Referee->EndPhaseIn(UE_BIG_NUMBER);
	}
}

void AOneOnOneGameMode::StartMatch()
{
	Referee->HumanSide = CVarWatch.GetValueOnGameThread() ? INDEX_NONE : You;
	Referee->StartMatch(FMath::Rand());
}

void AOneOnOneGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Referee)
	{
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		LabField::OpenLab(this, TEXT("BodyLabGameMode"));
		return;
	}
	// The mouse does not count for the first page: a click is needed before the game gets any keys.
	if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right) || (bWelcome && AMatchShow::PressedAnything(*PC, false)))
	{
		bWelcome = false;
		StartMatch();
	}
	if (AMatchHud* Hud = Cast<AMatchHud>(PC->GetHUD()))
	{
		Hud->Watch(Referee, Show);
		Hud->bWelcome = bWelcome;
	}

	// The referee makes fresh bodies for every carry. Watching follows the ball carrier.
	const bool bWatching = Referee->HumanSide == INDEX_NONE;
	const int32 Followed = bWatching ? Referee->GetCarrierSide() : You;
	Camera->Follow(Referee->GetPlayer(Followed), Referee->GetPlayer(1 - Followed), Followed != Referee->GetCarrierSide());
	if (PC->GetViewTarget() != Camera && !Show->IsReplaying())
	{
		PC->SetViewTarget(Camera);
	}
	Referee->HumanIntent = HumanControl::Read(*PC, Camera->Steer(HumanControl::Stick(*PC)), Referee->GetCarrierSide() == You);
}
