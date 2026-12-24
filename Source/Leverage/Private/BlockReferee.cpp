#include "BlockReferee.h"
#include "Athlete.h"
#include "BlockBrain.h"
#include "LabField.h"
#include "SimUnits.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsSettings.h"

namespace
{
	constexpr float SetSeconds = 1.5f;
	constexpr float WhistleSeconds = 1.8f;
	constexpr double AsideM = 0.25;       // how far off the middle the rusher lines up, so that no two tries start alike
	constexpr double StandingCm = 102.5;  // height of the pelvis

	FVector2D Place(const AAthlete* Player) { return FVector2D(Player->CentreOfMass()) * SimUnits::MPerCm; }
	FVector2D Velocity(const AAthlete* Player) { return FVector2D(Player->CentreOfMassVelocity()) * SimUnits::MPerCm; }
}

ABlockReferee::ABlockReferee()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void ABlockReferee::PaintLane(UWorld* World)
{
	using namespace BlockDrill;
	const FLinearColor White(0.9f, 0.9f, 0.9f);
	const double Width = LaneHalfWidthM * 2 * SimUnits::CmPerM;
	const double Line = LineWidthM * SimUnits::CmPerM;
	const double Back = -1 * SimUnits::CmPerM;
	const double Length = (SpotM + 1.5) * SimUnits::CmPerM;
	for (const double Side : {-0.5, 0.5})
	{
		LabField::AddBox(World, FVector((Back + Length) * 0.5, Side * Width, 0), FVector(Length - Back, Line, 5), White);
	}
	LabField::AddBox(World, FVector(BlockerM * 0.5 * SimUnits::CmPerM, 0, 0), FVector(Line, Width, 5), White);
	const double Spot = SpotRadiusM * 2 * SimUnits::CmPerM;
	LabField::AddBox(World, FVector(SpotM * SimUnits::CmPerM, 0, 0), FVector(Spot, Spot, 6), FLinearColor(0.9f, 0.55f, 0.03f));
}

void ABlockReferee::StartMatch(int32 Seed)
{
	Random.Initialize(Seed);
	Match = BlockDrill::FMatch();
	SetUpTry();
}

void ABlockReferee::SetUpTry()
{
	BlockerSide = Match.Blocker();
	Rush = BlockDrill::FRush();
	const double Aside = Random.FRandRange(-AsideM, AsideM);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Players[Side])
		{
			Players[Side]->Destroy();
		}
		// The same body on both sides, so the better player wins.
		const bool bBlocks = Side == BlockerSide;
		const FTransform Start(FRotator(0, bBlocks ? 180 : 0, 0), FVector(bBlocks ? BlockDrill::BlockerM : 0, bBlocks ? 0 : Aside, 0) * SimUnits::CmPerM + FVector(0, 0, StandingCm));
		AAthlete* Player = GetWorld()->SpawnActorDeferred<AAthlete>(AAthlete::StaticClass(), Start, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Side == 1)
		{
			// Practice colours.
			Player->JerseyColor = FLinearColor(0.75f, 0.2f, 0.02f);
			Player->TrimColor = FLinearColor(0.9f, 0.88f, 0.82f);
			Player->PantsColor = FLinearColor(0.32f, 0.33f, 0.34f);
			Player->HelmetColor = FLinearColor(0.02f, 0.022f, 0.026f);
			Player->SkinColor = FLinearColor(0.09f, 0.042f, 0.024f);
			Player->JerseyNumber = 71;
		}
		Player->FinishSpawning(Start);
		Player->Intent.bBlock = true; // both wait low, hands ready
		Players[Side] = Player;
		Brains[Side] = MakeShared<FBlockBrain>(Random.RandHelper(MAX_int32));
	}
	Phase = EPhase::Set;
	PhaseTime = 0.f;
}

void ABlockReferee::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Physics covers no more than this of a long frame, and the clock must not run on while the rusher stands still.
	const UPhysicsSettings* Settings = UPhysicsSettings::Get();
	DeltaSeconds = FMath::Min(DeltaSeconds, Settings->MaxSubstepDeltaTime * Settings->MaxSubsteps);
	PhaseTime += DeltaSeconds;
	switch (Phase)
	{
	case EPhase::Set:
		if (PhaseTime > SetSeconds)
		{
			Phase = EPhase::Live;
		}
		break;
	case EPhase::Live:
	{
		Steer(DeltaSeconds);
		const AAthlete* Rusher = Players[1 - BlockerSide];
		const FBox2D& Trodden = Rusher->GetTrodden();
		if (Rush.Watch({Place(Rusher), Trodden.bIsValid ? FBox2D(Trodden.Min * SimUnits::MPerCm, Trodden.Max * SimUnits::MPerCm) : FBox2D(ForceInit), Rusher->IsDown()}, DeltaSeconds) != BlockDrill::ECall::Live)
		{
			Match.Record(Rush);
			for (AAthlete* Player : Players)
			{
				Player->Intent.Move = FVector::ZeroVector;
			}
			Phase = EPhase::Whistle;
			PhaseTime = 0.f;
		}
		break;
	}
	case EPhase::Whistle:
		if (PhaseTime > WhistleSeconds)
		{
			if (Match.IsOver())
			{
				Phase = EPhase::Final;
			}
			else
			{
				SetUpTry();
			}
		}
		break;
	case EPhase::Final:
		break;
	}
}

void ABlockReferee::Steer(float DeltaSeconds)
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side == HumanSide)
		{
			Players[Side]->Intent = HumanIntent;
			continue;
		}
		const AAthlete* Me = Players[Side];
		const AAthlete* Them = Players[1 - Side];
		const FSight Sight{Place(Me), Velocity(Me), Place(Them), Velocity(Them), false};
		Players[Side]->Intent = Side == BlockerSide ? Brains[Side]->Block(Sight, DeltaSeconds) : Brains[Side]->Rush(Sight, DeltaSeconds);
	}
}
