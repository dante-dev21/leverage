#include "Show/MatchShow.h"
#include "Show/HitWatch.h"
#include "Show/MatchSound.h"
#include "Show/Replay.h"
#include "Athlete.h"
#include "ChaseCamera.h"
#include "Football.h"
#include "OneOnOneReferee.h"
#include "SimUnits.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

using EPhase = AOneOnOneReferee::EPhase;

namespace
{
	TAutoConsoleVariable<bool> CVarSound(TEXT("lev.Sound"), true, TEXT("Sound in one on one. The M key switches it."));
	TAutoConsoleVariable<bool> CVarReplay(TEXT("lev.Replay"), true, TEXT("Show a replay after a tackle, a touchdown or a fumble. The V key switches it."));

	const FKey LevelKeys[3] = {EKeys::One, EKeys::Two, EKeys::Three};

	constexpr float LookSeconds = 0.7f;   // at the real thing before the replay
	constexpr float NoSkipSeconds = 0.3f; // for keys that were meant for the run
	// The impulse of one frame that sounds and shakes as hard as it gets. In 80 carries of the computer against itself at 60 fps (lev.MeasureShow 8 1 60)
	// one in ten was over 83, 133 and 29, and the hardest had 221, 237 and 110. With more frames a second, each frame gets less of a blow.
	constexpr float HardestBodyNs = 100.f;
	constexpr float HardestFallNs = 200.f;
	constexpr float HardestStepNs = 35.f;
	constexpr double WhistleAsideCm = 600;
	constexpr double MouthCm = 170;

	constexpr float BrokenHoldSeconds = 0.15f; // a grip that lasted this long was a tackle to break
	constexpr float ThrillSeconds = 1.6f;
}

AMatchShow::AMatchShow()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

bool AMatchShow::WantsSound()
{
	return CVarSound.GetValueOnGameThread();
}

bool AMatchShow::WantsReplays()
{
	return CVarReplay.GetValueOnGameThread();
}

bool AMatchShow::WantsQuickFeet()
{
	const IConsoleVariable* Push = IConsoleManager::Get().FindConsoleVariable(TEXT("lev.Push"));
	return Push && Push->GetFloat() > 0;
}

bool AMatchShow::IsReplaying() const
{
	return Replay && Replay->IsPlaying();
}

void AMatchShow::Watch(AOneOnOneReferee* InReferee, AChaseCamera* InCamera)
{
	Referee = InReferee;
	Camera = InCamera;
	Hits = NewObject<UHitWatch>(this);
	Sound = NewObject<UMatchSound>(this);
	Sound->Open();
	Replay = GetWorld()->SpawnActor<AReplay>();
	// The skins of the copies follow them, so they have to come after.
	Replay->FollowTick(*this);
}

bool AMatchShow::PressedAnything(const APlayerController& Player, bool bMouseToo)
{
	if (!Player.WasInputKeyJustPressed(EKeys::AnyKey))
	{
		return false;
	}
	static const TSet<FKey> Others = {EKeys::M, EKeys::V, EKeys::B, LevelKeys[0], LevelKeys[1], LevelKeys[2], EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftStick_Down, EKeys::Gamepad_LeftStick_Left, EKeys::Gamepad_LeftStick_Right,
		EKeys::Gamepad_RightStick_Up, EKeys::Gamepad_RightStick_Down, EKeys::Gamepad_RightStick_Left, EKeys::Gamepad_RightStick_Right};
	TArray<FKey> Keys;
	EKeys::GetAllKeys(Keys);
	return Keys.ContainsByPredicate([&](const FKey& Key)
	{
		return Key != EKeys::AnyKey && Key.IsDigital() && (bMouseToo || !Key.IsMouseButton()) && !Others.Contains(Key) && Player.WasInputKeyJustPressed(Key);
	});
}

void AMatchShow::ReadKeys(APlayerController* Player)
{
	if (Player && Player->WasInputKeyJustPressed(EKeys::M))
	{
		CVarSound->Set(!WantsSound(), ECVF_SetByConsole);
	}
	if (Player && Player->WasInputKeyJustPressed(EKeys::V))
	{
		CVarReplay->Set(!WantsReplays(), ECVF_SetByConsole);
	}
	if (Player && Player->WasInputKeyJustPressed(EKeys::B))
	{
		// It only turns the switch. The athletes read it, and do the rest themselves.
		if (IConsoleVariable* Push = IConsoleManager::Get().FindConsoleVariable(TEXT("lev.Push")))
		{
			Push->Set(WantsQuickFeet() ? 0.f : 1.f, ECVF_SetByConsole);
		}
	}
	for (int32 Level = 0; Player && Level < 3; ++Level)
	{
		if (Player->WasInputKeyJustPressed(LevelKeys[Level]))
		{
			AOneOnOneReferee::SetLevel(Level);
		}
	}
	Sound->SetVolume(WantsSound() ? 1.f : 0.f);
}

void AMatchShow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Referee || !Referee->GetPlayer(0))
	{
		return;
	}
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	ReadKeys(Player);

	const EPhase Phase = Referee->GetPhase();
	if (Referee->GetPlayer(Referee->GetCarrierSide()) != Carrier())
	{
		StartCarry();
		if (Player && Camera)
		{
			Player->SetViewTarget(Camera);
		}
	}
	const bool bChanged = static_cast<int32>(Phase) != PhaseBefore;
	PhaseBefore = static_cast<int32>(Phase);
	if (bChanged && Phase == EPhase::Live)
	{
		Sound->Play(ENoise::Chirp, Referee->GetBall()->GetActorLocation() + FVector(-300, WhistleAsideCm, MouthCm), 0.3f, 1.06f);
	}
	if (bChanged && Phase == EPhase::Final)
	{
		Replay->Stop();
		if (Player && Camera)
		{
			Player->SetViewTarget(Camera);
		}
	}

	if (Replay->IsPlaying())
	{
		ReplayTime += DeltaSeconds;
		if (Replay->Advance(DeltaSeconds) && Referee->GetCarry().GetCall() == OneOnOne::ECall::Tackled)
		{
			Sound->Play(ENoise::HardPads, Replay->MarkedPlace(), 0.5f, 0.55f);
		}
		const bool bSkip = !WantsReplays() || (Player && ReplayTime > NoSkipSeconds && PressedAnything(*Player, true));
		if (bSkip || Replay->IsOver())
		{
			SkipReplay();
		}
		Hits->Gather(DeltaSeconds);
	}
	else
	{
		HearAndSee(DeltaSeconds);
		if (bChanged && Phase == EPhase::Whistle)
		{
			BlowWhistle();
		}
		WhistleTime += DeltaSeconds;
		if (bReplayDue && Phase == EPhase::Whistle && WhistleTime > LookSeconds)
		{
			bReplayDue = false;
			ReplayTime = 0;
			AAthlete* const Both[2] = {Carrier(), Defender()};
			if (WantsReplays() && Replay->Start(Both, Referee->GetBall())) // they may have been turned off since the whistle
			{
				Referee->EndPhaseIn(UE_BIG_NUMBER);
				if (Player)
				{
					Player->SetViewTarget(Replay);
				}
			}
		}
	}
	FeelMood(DeltaSeconds);
}

void AMatchShow::SkipReplay()
{
	Referee->EndPhaseIn(0); // the last picture stays until the referee has moved on
}

void AMatchShow::StartCarry()
{
	const int32 Side = Referee->GetCarrierSide();
	Players[0] = Referee->GetPlayer(Side);
	Players[1] = Referee->GetPlayer(1 - Side);
	Hits->Watch(Players[0], Players[1]);
	Replay->Stop();
	Replay->Forget();
	bReplayDue = false;
	bBroke = false;
	HeldFor = 0;
	BallFell = 0;
	if (Referee->GetMatch().Side(0).Carries == 0)
	{
		Results.Reset();
	}
}

void AMatchShow::BlowWhistle()
{
	const OneOnOne::FCarry& Carry = Referee->GetCarry();
	const OneOnOne::ECall Call = Carry.GetCall();
	const FVector Ball = Referee->GetBall()->GetActorLocation();
	Results.Add({Referee->GetCarrierSide(), Call, Carry.WholeYards()});
	WhistleTime = 0;
	Sound->Play(ENoise::Whistle, Ball + FVector(-300, WhistleAsideCm, MouthCm), 0.45f);
	if (Call == OneOnOne::ECall::Touchdown)
	{
		Thrill = 2.2f; // more than everything, so that it lasts
	}
	else if (Call == OneOnOne::ECall::Fumble)
	{
		Thrill = FMath::Max(Thrill, 1.f);
	}
	// A touchdown and a fumble are about this very moment. A tackle is about the hit, which came before.
	if (Call != OneOnOne::ECall::Tackled)
	{
		Replay->Mark(Ball, UE_BIG_NUMBER);
	}
	Replay->End(Ball);
	bReplayDue = WantsReplays() && (Call == OneOnOne::ECall::Touchdown || Call == OneOnOne::ECall::Tackled || Call == OneOnOne::ECall::Fumble);
}

void AMatchShow::HearAndSee(float DeltaSeconds)
{
	const AAthlete* const Both[2] = {Carrier(), Defender()};
	Replay->Record(Both, Referee->GetBall(), DeltaSeconds);
	for (const FHit& Hit : Hits->Gather(DeltaSeconds))
	{
		Play(Hit);
	}
	HearBall(DeltaSeconds);
}

void AMatchShow::Play(const FHit& Hit)
{
	const float HardestNs = Hit.Kind == FHit::EKind::Step ? HardestStepNs : Hit.Kind == FHit::EKind::Fall ? HardestFallNs : HardestBodyNs;
	const float Hard = FMath::Min(Hit.ImpulseNs / HardestNs, 1.f);
	switch (Hit.Kind)
	{
	case FHit::EKind::Step:
		Sound->Play(ENoise::Step, Hit.Where, FMath::Lerp(0.12f, 0.5f, Hard));
		return;
	case FHit::EKind::Fall:
		Sound->Play(ENoise::Fall, Hit.Where, FMath::Lerp(0.25f, 0.9f, FMath::Sqrt(Hard)), 1.1f - 0.2f * Hard);
		break;
	case FHit::EKind::Body:
		Sound->Play(Hard > 0.3f ? ENoise::HardPads : ENoise::SoftPads, Hit.Where, FMath::Lerp(0.2f, 1.f, FMath::Sqrt(Hard)), 1.12f - 0.22f * Hard);
		if (Hit.bHelmet)
		{
			Sound->Play(ENoise::Helmet, Hit.Where, 0.6f * FMath::Sqrt(Hard));
		}
		Replay->Mark(Hit.Where, Hit.ImpulseNs, Hit.Ago);
		if (Referee->GetPhase() == EPhase::Live)
		{
			Thrill = FMath::Max(Thrill, 0.7f * Hard);
		}
		break;
	}
	if (Camera)
	{
		Camera->Jolt(Hit.Where, Hard);
	}
}

void AMatchShow::HearBall(float DeltaSeconds)
{
	const AFootball* Ball = Referee->GetBall();
	const FVector Velocity = Ball->GetBody()->GetPhysicsLinearVelocity();
	constexpr double LeastCm = 120;     // a second, that the ground took out of it
	constexpr double OnGroundCm = 25;
	const double Stopped = Velocity.Z + BallFell;
	if (!Ball->IsHeld() && Stopped > LeastCm && Ball->GetActorLocation().Z < OnGroundCm)
	{
		Sound->Play(ENoise::Bounce, Ball->GetActorLocation(), FMath::GetMappedRangeValueClamped(FVector2D(LeastCm, 700), FVector2D(0.15, 0.6), Stopped));
	}
	BallFell = -Velocity.Z;
}

void AMatchShow::FeelMood(float DeltaSeconds)
{
	float Tension = 0;
	if (Referee->GetPhase() == EPhase::Live)
	{
		Tension = 0.7f * FMath::Square(FMath::Clamp(static_cast<float>(Referee->GetCarry().Yards() / (OneOnOne::LaneLengthM / OneOnOne::MPerYard)), 0.f, 1.f));
		const bool bHeld = Defender()->IsWrapping();
		// He tore himself loose, or ran on while the other one lies there.
		const bool bLoose = !bHeld && Carrier()->IsUp() && (HeldFor > BrokenHoldSeconds || (HeldFor > 0 && !Defender()->IsUp()));
		if (bLoose && !bBroke)
		{
			bBroke = true;
			Thrill = FMath::Max(Thrill, 1.f);
		}
		HeldFor = bHeld ? HeldFor + DeltaSeconds : 0;
	}
	Thrill *= FMath::Exp(-DeltaSeconds / ThrillSeconds);
	const float Wanted = FMath::Clamp(FMath::Max(Tension, Thrill), 0.f, 1.f);
	Mood = FMath::FInterpTo(Mood, Wanted, DeltaSeconds, Wanted > Mood ? 5.f : 0.9f);
	Sound->Crowd(Mood);
}
