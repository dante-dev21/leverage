#include "OneOnOneGameMode.h"
#include "Athlete.h"
#include "ChaseCamera.h"
#include "HumanControl.h"
#include "LabField.h"
#include "LabHud.h"
#include "OneOnOneReferee.h"
#include "SimUnits.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr int32 You = 0;
	constexpr int32 Them = 1;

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

	FString CallText(const OneOnOne::FCarry& Carry)
	{
		const int32 Yards = Carry.WholeYards();
		const FString Gain = FString::Printf(TEXT(" after %d %s"), Yards, Yards == 1 ? TEXT("yard") : TEXT("yards"));
		switch (Carry.GetCall())
		{
		case OneOnOne::ECall::Touchdown: return TEXT("TOUCHDOWN!");
		case OneOnOne::ECall::Tackled: return TEXT("Down") + Gain;
		case OneOnOne::ECall::OutOfBounds: return TEXT("Out of bounds") + Gain;
		case OneOnOne::ECall::NoProgress: return TEXT("Stopped") + Gain;
		case OneOnOne::ECall::Fumble: return TEXT("Fumble!");
		default: return FString();
		}
	}
}

AOneOnOneGameMode::AOneOnOneGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	HUDClass = ALabHud::StaticClass();
}

void AOneOnOneGameMode::BeginPlay()
{
	Super::BeginPlay();
	LabField::Build(GetWorld());
	PaintLane(GetWorld());
	Camera = GetWorld()->SpawnActor<AChaseCamera>();
	Referee = GetWorld()->SpawnActor<AOneOnOneReferee>();
	StartMatch();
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
	if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		StartMatch();
	}

	// The referee makes fresh bodies for every carry. Watching follows the ball carrier.
	const bool bWatching = Referee->HumanSide == INDEX_NONE;
	const bool bMyBall = Referee->GetCarrierSide() == You;
	const int32 Followed = bWatching ? Referee->GetCarrierSide() : You;
	Camera->Follow(Referee->GetPlayer(Followed), Referee->GetPlayer(1 - Followed), Followed != Referee->GetCarrierSide());
	if (PC->GetViewTarget() != Camera)
	{
		PC->SetViewTarget(Camera);
	}
	Referee->HumanIntent = HumanControl::Read(*PC, Camera->Steer(HumanControl::Stick(*PC)), bMyBall);

	const OneOnOne::FMatch& Match = Referee->GetMatch();
	FString Banner;
	switch (Referee->GetPhase())
	{
	case AOneOnOneReferee::EPhase::Set:
		Banner = bMyBall ? TEXT("Your ball: reach the gold line") : TEXT("Defend: bring them down");
		break;
	case AOneOnOneReferee::EPhase::Whistle:
		Banner = CallText(Referee->GetCarry());
		break;
	case AOneOnOneReferee::EPhase::Final:
		Banner = FString(Match.Winner() == You ? TEXT("You win!") : Match.Winner() == Them ? TEXT("You lose.") : TEXT("A tie.")) + TEXT("  Press R to play again");
		break;
	default:
		break;
	}
	const OneOnOne::FSide& Us = Match.Side(You);
	const OneOnOne::FSide& Other = Match.Side(Them);
	ALabHud::Show(PC, FString::Printf(TEXT("YOU %d TD, %d yd    THEM %d TD, %d yd    carry %d of %d"), Us.Touchdowns, Us.Yards, Other.Touchdowns, Other.Yards,
		FMath::Min(OneOnOne::CarriesEach, FMath::Min(Us.Carries, Other.Carries) + 1), OneOnOne::CarriesEach),
		bMyBall ? FLinearColor(0.3f, 0.85f, 0.85f) : FLinearColor(1.f, 0.75f, 0.45f),
		bMyBall ? TEXT("WASD: run   Ctrl: get low and cover the ball   Hold left mouse: stiff arm   R: new match   Tab: body lab") : TEXT("WASD: run   Ctrl: get low   Hold left mouse: wrap up   R: new match   Tab: body lab"), Banner);
}
