#include "ChaseCamera.h"
#include "Athlete.h"
#include "Camera/CameraComponent.h"

namespace
{
	// Low and close, because the grass that rushes past near the lens is most of what makes a runner look fast.
	constexpr double DistanceCm = 440;
	constexpr double PitchDeg = -15;
	constexpr double FocusHeightCm = 175;
	// To the left of him, or his helmet hides whoever comes straight at him. He mostly carries the ball on the right, so this side also shows his free arm.
	constexpr double AsideCm = 70;
	constexpr double TurnRateDeg = 120;    // a second
	constexpr double DownTurnRateDeg = 270; // once its own player is off his feet: until he is up again, nobody steers by the view
	constexpr double SwingDeg = 60;        // the view is swinging round while it has this far to go
	constexpr double StickEdge = 0.25;     // a stick this far over means that way
	constexpr double StickBack = 0.05;     // and goes on meaning it until it is back here
	constexpr double TurnFromCm = 150;     // an opponent closer than this can be anywhere, so the view holds still

	constexpr float StillFov = 74;
	constexpr float WideFov = 90;      // at full speed
	constexpr double WideFromCm = 200; // a second
	constexpr double WideToCm = 800;
	constexpr float ShakeDeg = 0.9f;   // at most
	constexpr float ShakeSeconds = 0.13f;
	constexpr float ShakeHz = 11;
	constexpr double ShakeFarCm = 1500; // and nobody feels it further away
}

AChaseCamera::AChaseCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // look at where the bodies are, not where they were
	GetCameraComponent()->bConstrainAspectRatio = false;
	GetCameraComponent()->SetFieldOfView(StillFov);
}

void AChaseCamera::Follow(const AAthlete* InMine, const AAthlete* InOpponent, bool bInFaceOpponent)
{
	const bool bCut = Mine != InMine;
	Mine = InMine;
	Opponent = InOpponent;
	bFaceOpponent = bInFaceOpponent;
	if (bCut && InMine)
	{
		At = Focus();
		Yaw = WantedYaw();
		HeldBack = HeldSide = FVector::ZeroVector;
	}
}

FVector AChaseCamera::Focus() const
{
	const FVector Body = Mine->CentreOfMass();
	return FVector(Body.X, Body.Y, FocusHeightCm);
}

double AChaseCamera::WantedYaw() const
{
	if (!bFaceOpponent || !Opponent.IsValid())
	{
		return 0;
	}
	const FVector To = Opponent->CentreOfMass() - Mine->CentreOfMass();
	return To.Size2D() < TurnFromCm ? Yaw : To.Rotation().Yaw;
}

FVector AChaseCamera::Steer(const FVector& Stick)
{
	const FVector Way = Stick.GetSafeNormal();
	const FVector Plain = FRotator(0, Yaw, 0).RotateVector(Stick);
	const bool bBack = Way.X < -StickEdge;
	const bool bSide = FMath::Abs(Way.Y) > StickEdge;
	// Whoever holds forward wants to go wherever the view goes. Whoever lies on the ground goes nowhere yet: when he is up again, the keys
	// go by the view he sees then.
	const bool bFree = !Mine.IsValid() || !Mine->IsUp() || Way.X > 0.5;
	if (bFree || Way.X > -StickBack)
	{
		HeldBack = FVector::ZeroVector;
	}
	if (bFree || Way.Y * SideSign < StickBack)
	{
		HeldSide = FVector::ZeroVector;
	}
	if (bFree)
	{
		return Plain;
	}
	const double Next = WantedYaw();
	const bool bHeld = !HeldBack.IsZero() || !HeldSide.IsZero();
	if (!bHeld && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Next)) <= SwingDeg)
	{
		return Plain;
	}
	auto Pointing = [](double ViewYaw, const FVector& Key) { return FRotator(0, ViewYaw, 0).RotateVector(Key); };
	// A key that joins a held one goes at right angles to it, so that the two never cancel out. Which of the two ways, the view decides:
	// for sideways the one it is swinging to, because that is where the chase goes.
	auto Beside = [](const FVector& Held, const FVector& Near)
	{
		const FVector Turned(-Held.Y, Held.X, 0);
		return (Turned | Near) < 0 ? -Turned : Turned;
	};
	const FVector OldBack = HeldBack;
	if (bBack && HeldBack.IsZero())
	{
		const FVector Now = Pointing(Yaw, FVector(-1, 0, 0));
		HeldBack = HeldSide.IsZero() ? Now : Beside(HeldSide, Now);
	}
	if (bSide && HeldSide.IsZero())
	{
		SideSign = Way.Y < 0 ? -1 : 1;
		// When it is a close call, go to the man they are chasing.
		HeldSide = OldBack.IsZero() ? Pointing(Yaw, FVector(0, SideSign, 0)) : Beside(OldBack, Pointing(Next, FVector(0.7, SideSign, 0)));
	}
	return HeldBack * FMath::Max(0.0, -Stick.X) + HeldSide * FMath::Abs(Stick.Y);
}

void AChaseCamera::Jolt(const FVector& Where, float Hard)
{
	const float Felt = Hard * FMath::Max(0.0, 1 - FVector::Dist2D(Where, At) / ShakeFarCm);
	if (Felt > Shake)
	{
		Shake = Felt;
		ShakeTime = 0;
	}
}

void AChaseCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Mine.IsValid())
	{
		return;
	}
	At = FMath::VInterpTo(At, Focus(), DeltaSeconds, 9.f);
	const double Turn = FMath::FindDeltaAngleDegrees(Yaw, WantedYaw()) * 4.0;
	const double Most = Mine->IsUp() ? TurnRateDeg : DownTurnRateDeg;
	Yaw = FRotator::NormalizeAxis(Yaw + FMath::Clamp(Turn, -Most, Most) * DeltaSeconds);
	const FRotator View(PitchDeg, Yaw, 0);
	ShakeTime += DeltaSeconds;
	Shake *= FMath::Exp(-DeltaSeconds / ShakeSeconds);
	const float Swing = UE_TWO_PI * ShakeHz * ShakeTime;
	const FRotator Shaken(ShakeDeg * Shake * FMath::Sin(Swing), 0.6f * ShakeDeg * Shake * FMath::Sin(0.8f * Swing), 0);
	SetActorLocationAndRotation(At - View.Vector() * DistanceCm - FRotationMatrix(View).GetUnitAxis(EAxis::Y) * AsideCm, View + Shaken);
	const double Speed = Mine->CentreOfMassVelocity().Size2D();
	const float Fov = FMath::Lerp(StillFov, WideFov, static_cast<float>(FMath::SmoothStep(WideFromCm, WideToCm, Speed)));
	GetCameraComponent()->SetFieldOfView(FMath::FInterpTo(GetCameraComponent()->FieldOfView, Fov, DeltaSeconds, 2.f));
}
