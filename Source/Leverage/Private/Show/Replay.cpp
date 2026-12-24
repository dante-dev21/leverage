#include "Show/Replay.h"
#include "Athlete.h"
#include "Football.h"
#include "Look/AthleteSkin.h"
#include "SimUnits.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"

using namespace BodyPlan;

namespace
{
	constexpr double KeepSeconds = 4;
	constexpr double LongestSeconds = 3.2; // on the screen
	constexpr double LeadSeconds = 0.4;    // of what led up to the marked moment, at least
	constexpr double AfterSeconds = 0.75;  // of what followed it
	constexpr double DownSeconds = 0.2;    // of what followed the end of the play
	constexpr double HalfSeconds = 0.75;   // after which a blow counts half as much
	constexpr float Quick = 0.85f;         // speed on the way there and afterwards
	constexpr float Slow = 0.38f;          // speed around the moment itself
	constexpr float SlowEnough = 0.6f;     // the same when a long struggle has to fit in
	constexpr double SlowFrom = -0.22;     // seconds from the moment
	constexpr double SlowTo = 0.4;
	constexpr double EaseSeconds = 0.18;

	constexpr double AsideCm = 560; // on the sunny side
	constexpr double EyeCm = 58;
	constexpr double LookAtCm = 92;
	constexpr double TogetherCm = 250; // this far apart the players both fit in
	constexpr double ApartCm = 450;    // and this far apart the picture is about the ball carrier alone
}

AReplay::AReplay()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		TArray<TObjectPtr<UPrimitiveComponent>> Body;
		for (const FSegmentPlan& Segment : Segments())
		{
			UBoxComponent* Part = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("%s%d"), Segment.Name, Side));
			Part->SetupAttachment(RootComponent);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetGenerateOverlapEvents(false);
			Part->SetCanEverAffectNavigation(false);
			Parts.Add(Part);
			Body.Add(Part);
		}
		Skins[Side] = CreateDefaultSubobject<UAthleteSkin>(*FString::Printf(TEXT("Skin%d"), Side));
		Skins[Side]->SetupAttachment(Body[Pelvis]);
		Skins[Side]->Follow(Body);
		Skins[Side]->PrimaryComponentTick.bStartWithTickEnabled = false;
	}
	BallCopy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	BallCopy->SetupAttachment(RootComponent);
	BallCopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
	Lens->SetupAttachment(RootComponent);
	Lens->SetFieldOfView(42.f);
	Lens->bConstrainAspectRatio = false;
	SetActorHiddenInGame(true);
}

void AReplay::FollowTick(AActor& Mover)
{
	for (UAthleteSkin* Skin : Skins)
	{
		Skin->PrimaryComponentTick.AddPrerequisite(&Mover, Mover.PrimaryActorTick);
	}
}

void AReplay::Record(const AAthlete* const (&Players)[2], const AFootball* Ball, float DeltaSeconds)
{
	Now += DeltaSeconds;
	while (Frames.Num() > 0 && Frames.First().Time < Now - KeepSeconds)
	{
		Frames.PopFront();
	}
	FFrame& Frame = Frames.Emplace_GetRef();
	Frame.Time = Now;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 Segment = 0; Segment < Count; ++Segment)
		{
			Frame.Parts[Side][Segment] = Players[Side]->GetPart(static_cast<ESegment>(Segment))->GetComponentTransform();
		}
	}
	Frame.Ball = Ball->GetActorTransform();
}

void AReplay::Mark(const FVector& Where, float Weight, float Ago)
{
	const double Then = Now - Ago;
	// Bodies that come to rest after the whistle can hit each other harder than in the tackle.
	const bool bTooLate = Ended >= 0 && Then > Ended - UE_KINDA_SMALL_NUMBER;
	// He may have shaken off a hard hit and gone down in a softer one later.
	if (!bTooLate && Weight > MarkedWeight * FMath::Pow(0.5, (Then - Marked) / HalfSeconds))
	{
		Marked = Then;
		MarkedAt = Where;
		MarkedWeight = Weight;
	}
}

void AReplay::End(const FVector& Where)
{
	Ended = Now;
	EndedAt = Where;
}

void AReplay::Forget()
{
	Frames.Reset();
	Marked = Ended = -1;
	MarkedWeight = 0;
}

bool AReplay::FindStart()
{
	To = FMath::Min(Now, FMath::Max(Marked + AfterSeconds, Ended + DownSeconds));
	// Go back from the end for as long as there is time to show.
	int32 First = Frames.Num() - 1;
	for (double Shown = 0; First > 0 && Shown < LongestSeconds; --First)
	{
		const double Until = FMath::Min(To, Frames[First].Time);
		Shown += FMath::Max(0.0, Until - Frames[First - 1].Time) / Speed(Until);
	}
	Clock = Frames[First].Time;
	return Clock <= Marked - LeadSeconds;
}

bool AReplay::Start(AAthlete* const (&Players)[2], AFootball* Ball)
{
	if (Frames.Num() < 2 || Ended < 0)
	{
		return false;
	}
	// Both the hit and the moment he is down belong in the picture. When they are far apart, that leaves less time for slow motion.
	Slowest = Slow;
	while (!FindStart() && Slowest < SlowEnough)
	{
		Slowest += 0.02f;
	}
	if (!FindStart())
	{
		// Too far apart, the hit is no longer in the recording, or he was pulled down without one. Then it is about how he went down.
		Marked = Ended;
		MarkedAt = EndedAt;
		Slowest = Slow;
		FindStart();
	}
	bPlaying = true;

	AActor* const Real[3] = {Players[0], Players[1], Ball};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Hidden[Index] = Real[Index];
		Real[Index]->SetActorHiddenInGame(true);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (const UAthleteSkin* Worn = Players[Side]->FindComponentByClass<UAthleteSkin>())
		{
			Skins[Side]->Wear(Worn->GetMaterial(0));
			Skins[Side]->SetMaterial(0, Worn->GetMaterial(0));
		}
	}
	if (const UStaticMeshComponent* Leather = Ball->FindComponentByClass<UStaticMeshComponent>())
	{
		BallCopy->SetStaticMesh(Leather->GetStaticMesh());
		BallCopy->SetMaterial(0, Leather->GetMaterial(0));
	}
	SetActorHiddenInGame(false);
	Show(Clock);
	At = Focus();
	Aim(0);
	for (UAthleteSkin* Skin : Skins)
	{
		Skin->SetComponentTickEnabled(FApp::CanEverRender());
		Skin->RefreshBoneTransforms();
	}
	return true;
}

float AReplay::Speed(double Time) const
{
	const double Since = Time - Marked;
	const double In = FMath::SmoothStep(SlowFrom - EaseSeconds, SlowFrom, Since);
	const double Out = 1 - FMath::SmoothStep(SlowTo, SlowTo + EaseSeconds, Since);
	return FMath::Lerp(Quick, Slowest, static_cast<float>(In * Out));
}

bool AReplay::Advance(float DeltaSeconds)
{
	const double Before = Clock;
	Clock = FMath::Min(To, Clock + DeltaSeconds * Speed(Clock));
	Show(Clock);
	Aim(DeltaSeconds);
	return Before < Marked && Clock >= Marked;
}

void AReplay::Show(double Time)
{
	int32 Next = 1;
	while (Next < Frames.Num() - 1 && Frames[Next].Time < Time)
	{
		++Next;
	}
	const FFrame& A = Frames[Next - 1];
	const FFrame& B = Frames[Next];
	const float Between = FMath::Clamp((Time - A.Time) / FMath::Max(B.Time - A.Time, UE_DOUBLE_SMALL_NUMBER), 0.0, 1.0);
	auto Mix = [Between](const FTransform& From, const FTransform& Onto)
	{
		return FTransform(FQuat::Slerp(From.GetRotation(), Onto.GetRotation(), Between), FMath::Lerp(From.GetLocation(), Onto.GetLocation(), Between));
	};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 Segment = 0; Segment < Count; ++Segment)
		{
			Parts[Side * Count + Segment]->SetWorldTransform(Mix(A.Parts[Side][Segment], B.Parts[Side][Segment]));
		}
	}
	BallCopy->SetWorldTransform(Mix(A.Ball, B.Ball));
}

const UPrimitiveComponent* AReplay::GetPart(int32 Side, ESegment Segment) const
{
	return Parts[Side * Count + Segment];
}

FVector AReplay::Focus() const
{
	const FVector Carrier = GetPart(0, Pelvis)->GetComponentLocation();
	const FVector ToOther = GetPart(1, Pelvis)->GetComponentLocation() - Carrier;
	const double Together = 1 - FMath::SmoothStep(TogetherCm, ApartCm, ToOther.Size2D());
	const FVector Middle = Carrier + ToOther * 0.5 * Together;
	return FVector(Middle.X, Middle.Y, LookAtCm);
}

void AReplay::Aim(float DeltaSeconds)
{
	At = FMath::VInterpTo(At, Focus(), DeltaSeconds, 5.f);
	const FVector Eye(At.X - 40, At.Y - AsideCm, EyeCm);
	Lens->SetWorldLocationAndRotation(Eye, (At - Eye).Rotation());
}

void AReplay::Stop()
{
	if (!bPlaying)
	{
		return;
	}
	bPlaying = false;
	SetActorHiddenInGame(true);
	for (UAthleteSkin* Skin : Skins)
	{
		Skin->SetComponentTickEnabled(false);
	}
	for (const TWeakObjectPtr<AActor>& Real : Hidden)
	{
		if (Real.IsValid())
		{
			Real->SetActorHiddenInGame(false);
		}
	}
}
