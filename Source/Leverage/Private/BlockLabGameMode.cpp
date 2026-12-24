#include "BlockLabGameMode.h"
#include "Athlete.h"
#include "BlockReferee.h"
#include "ChaseCamera.h"
#include "HumanControl.h"
#include "LabField.h"
#include "LabHud.h"
#include "SimUnits.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr int32 You = 0;
	constexpr int32 Them = 1;

	FString CallText(BlockDrill::ECall Call, bool bBlocked)
	{
		switch (Call)
		{
		case BlockDrill::ECall::GotThere: return bBlocked ? TEXT("He got to the spot") : TEXT("You got to the spot!");
		case BlockDrill::ECall::TooLate: return bBlocked ? TEXT("Time! You held him off") : TEXT("Time! He held you off");
		case BlockDrill::ECall::PutDown: return bBlocked ? TEXT("He is down. Your block!") : TEXT("You went down");
		case BlockDrill::ECall::OutOfLane: return bBlocked ? TEXT("He left the lane. Your block!") : TEXT("You left the lane");
		default: return FString();
		}
	}
}

ABlockLabGameMode::ABlockLabGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ALabHud::StaticClass();
}

void ABlockLabGameMode::BeginPlay()
{
	Super::BeginPlay();
	LabField::Build(GetWorld());
	ABlockReferee::PaintLane(GetWorld());
	Camera = GetWorld()->SpawnActor<AChaseCamera>();
	Referee = GetWorld()->SpawnActor<ABlockReferee>();
	StartMatch();
}

void ABlockLabGameMode::StartMatch()
{
	const IConsoleVariable* Watch = IConsoleManager::Get().FindConsoleVariable(TEXT("lev.Watch"));
	Referee->HumanSide = Watch && Watch->GetBool() ? INDEX_NONE : You;
	Referee->StartMatch(FMath::Rand());
}

void ABlockLabGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !Referee)
	{
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Tab))
	{
		LabField::OpenLab(this, TEXT("OneOnOneGameMode"));
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		StartMatch();
	}

	const bool bIBlock = Referee->GetBlockerSide() == You;
	Camera->Follow(Referee->GetPlayer(You), Referee->GetPlayer(Them), bIBlock);
	if (PC->GetViewTarget() != Camera)
	{
		PC->SetViewTarget(Camera);
	}
	// Nobody may take hold here. The button that wraps up elsewhere brings the rusher's hands into it, and a blocker always uses his.
	FPlayerIntent Mine = HumanControl::Read(*PC, Camera->Steer(HumanControl::Stick(*PC)), false);
	Mine.bBlock = bIBlock || Mine.bWrap;
	Mine.bWrap = false;
	Referee->HumanIntent = Mine;

	const BlockDrill::FMatch& Match = Referee->GetMatch();
	FString Banner;
	switch (Referee->GetPhase())
	{
	case ABlockReferee::EPhase::Set:
		Banner = bIBlock ? TEXT("Block: keep him off the gold spot behind you") : TEXT("Rush: get to the gold spot in 4 seconds");
		break;
	case ABlockReferee::EPhase::Whistle:
		Banner = CallText(Referee->GetRush().GetCall(), bIBlock);
		break;
	case ABlockReferee::EPhase::Final:
		Banner = FString(Match.Winner() == You ? TEXT("You win!") : Match.Winner() == Them ? TEXT("You lose.") : TEXT("A tie.")) + TEXT("  Press R to play again");
		break;
	default:
		break;
	}
	ALabHud::Show(PC, FString::Printf(TEXT("YOU %d    THEM %d    try %d of %d    %.1f s left"), Match.Wins(You), Match.Wins(Them), FMath::Min(Match.TriesPlayed() + (Referee->GetPhase() == ABlockReferee::EPhase::Whistle ? 0 : 1), BlockDrill::RushesEach * 2),
		BlockDrill::RushesEach * 2, Referee->GetRush().SecondsLeft()),
		bIBlock ? FLinearColor(0.3f, 0.85f, 0.85f) : FLinearColor(1.f, 0.75f, 0.45f),
		bIBlock ? TEXT("WASD: step, and drive into him   Ctrl: get low   R: start again   Tab: one on one") : TEXT("WASD: run   Ctrl: get low   Hold left mouse: hands on him and drive   R: start again   Tab: one on one"), Banner);
}
