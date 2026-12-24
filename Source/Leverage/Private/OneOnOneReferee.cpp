#include "OneOnOneReferee.h"
#include "Athlete.h"
#include "Football.h"
#include "OneOnOneBrain.h"
#include "SimUnits.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	constexpr float SetSeconds = 1.5f;
	constexpr float SettleSeconds = 0.5f; // for fresh bodies to stand still, before the person with the ball may set off
	constexpr float WhistleSeconds = 2.f;
	// Where the defender lines up, so that no two carries start alike.
	constexpr double NearestGapM = 8 * OneOnOne::MPerYard;
	constexpr double FarthestGapM = 12 * OneOnOne::MPerYard;
	constexpr double AsideM = 1.5;

	TAutoConsoleVariable<int32> CVarLevel(TEXT("lev.Level"), 1, TEXT("How well the computer thinks on the second side in one on one, from the next carry: 0 easy, 1 normal, 2 hard. The keys 1, 2 and 3 set it."));
	const FSkill Skills[3] = {{0.38, 2.5}, {}, {0.1, 1}};

	constexpr double StandingCm = 102.5; // height of the pelvis

	FVector2D Place(const AAthlete* Player) { return FVector2D(Player->CentreOfMass()) * SimUnits::MPerCm; }
	FVector2D Velocity(const AAthlete* Player) { return FVector2D(Player->CentreOfMassVelocity()) * SimUnits::MPerCm; }
}

AOneOnOneReferee::AOneOnOneReferee()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

int32 AOneOnOneReferee::GetLevel()
{
	return FMath::Clamp(CVarLevel.GetValueOnGameThread(), 0, 2);
}

void AOneOnOneReferee::SetLevel(int32 Level)
{
	CVarLevel->Set(Level, ECVF_SetByConsole);
}

void AOneOnOneReferee::StartMatch(int32 Seed)
{
	Random.Initialize(Seed);
	Match = OneOnOne::FMatch();
	SetUpCarry();
}

void AOneOnOneReferee::SetUpCarry()
{
	for (AActor* Old : {static_cast<AActor*>(Players[0]), static_cast<AActor*>(Players[1]), static_cast<AActor*>(Ball)})
	{
		if (Old)
		{
			Old->Destroy();
		}
	}
	CarrierSide = Match.Carrier();
	Carry = OneOnOne::FCarry();
	const FVector Opposite = FVector(Random.FRandRange(NearestGapM, FarthestGapM), Random.FRandRange(-AsideM, AsideM), 0) * SimUnits::CmPerM + FVector(0, 0, StandingCm);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bCarrier = Side == CarrierSide;
		Players[Side] = SetUpPlayer(Side, bCarrier ? FVector(0, 0, StandingCm) : Opposite, bCarrier ? 0.f : 180.f);
		Brains[Side] = MakeShared<FOneOnOneBrain>(Random.RandHelper(MAX_int32), Side == 1 ? Skills[GetLevel()] : FSkill());
	}
	Ball = GetWorld()->SpawnActor<AFootball>(FVector(0, 0, 300), FRotator::ZeroRotator, Params);
	Players[CarrierSide]->TakeBall(Ball);
	Phase = EPhase::Set;
	PhaseTime = 0.f;
	PhaseEnds = SetSeconds;
}

AAthlete* AOneOnOneReferee::SetUpPlayer(int32 Side, const FVector& Where, float Yaw)
{
	// The same body on both sides, so the better player wins.
	const FTransform Start(FRotator(0, Yaw, 0), Where);
	AAthlete* Player = GetWorld()->SpawnActorDeferred<AAthlete>(AAthlete::StaticClass(), Start, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Side == 1)
	{
		Player->JerseyColor = FLinearColor(0.62f, 0.56f, 0.45f);
		Player->TrimColor = FLinearColor(0.16f, 0.012f, 0.03f);
		Player->PantsColor = FLinearColor(0.13f, 0.01f, 0.026f);
		Player->HelmetColor = FLinearColor(0.02f, 0.022f, 0.026f);
		Player->SkinColor = FLinearColor(0.09f, 0.042f, 0.024f);
		Player->JerseyNumber = 54;
	}
	Player->FinishSpawning(Start);
	return Player;
}

OneOnOne::FView AOneOnOneReferee::Look() const
{
	const AAthlete* Carrier = Players[CarrierSide];
	const AFootball* Held = Carrier->GetBall();
	const FBox2D& Trodden = Carrier->GetTrodden();
	return {Held ? FVector2D(Held->GetActorLocation()) * SimUnits::MPerCm : Place(Carrier), FBox2D(Trodden.Min * SimUnits::MPerCm, Trodden.Max * SimUnits::MPerCm), Carrier->IsDown(), Held != nullptr};
}

void AOneOnOneReferee::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PhaseTime += DeltaSeconds;
	switch (Phase)
	{
	case EPhase::Set:
		// The person with the ball starts the carry by running. Not while something else holds the game up.
		if (PhaseTime > PhaseEnds || (HumanSide == CarrierSide && PhaseEnds <= SetSeconds && PhaseTime > SettleSeconds && HumanIntent.Move.Size2D() > 0.1))
		{
			Phase = EPhase::Live;
		}
		break;
	case EPhase::Live:
		Steer(DeltaSeconds);
		if (Carry.Watch(Look(), DeltaSeconds) != OneOnOne::ECall::Live)
		{
			Match.Record(Carry);
			// Pull up at the whistle. Nobody lets go of someone while both are falling.
			for (AAthlete* Player : Players)
			{
				Player->Intent.Move = FVector::ZeroVector;
			}
			Phase = EPhase::Whistle;
			PhaseTime = 0.f;
			PhaseEnds = WhistleSeconds;
		}
		break;
	case EPhase::Whistle:
		if (PhaseTime > PhaseEnds)
		{
			if (Match.IsOver())
			{
				Phase = EPhase::Final;
			}
			else
			{
				SetUpCarry();
			}
		}
		break;
	case EPhase::Final:
		break;
	}
}

void AOneOnOneReferee::Steer(float DeltaSeconds)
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
		const FSight Sight{Place(Me), Velocity(Me), Place(Them), Velocity(Them), Me->IsWrapping()};
		Players[Side]->Intent = Side == CarrierSide ? Brains[Side]->Carry(Sight, DeltaSeconds) : Brains[Side]->Defend(Sight, DeltaSeconds);
	}
}
