#include "Show/HitWatch.h"
#include "Athlete.h"
#include "SimUnits.h"

namespace
{
	constexpr float LeastBodyNs = 12.f;
	constexpr float LeastFallNs = 25.f;
	constexpr float LiftedSeconds = 0.08f; // a foot has to be off the grass this long before it can land again
	constexpr float ForgetSeconds = 0.15f;
	constexpr float Harder = 1.6f;         // than the push so far makes it a new blow
	// An arm often touches just before the shoulder hits. That is one blow, and should be one sound.
	constexpr float Light = 4.f;           // times the least that counts: after a touch no harder than this
	constexpr float WaitSeconds = 0.06f;   // wait this long for something harder
	constexpr float OneBlowSeconds = 0.1f; // so soon after a blow, a new one
	constexpr float MuchHarder = 2.f;      // has to be this much harder
}

void UHitWatch::FPush::Add(const FVector& Impulse, const FVector& Where, bool bHelmet)
{
	const float Ns = Impulse.Size() * SimUnits::MPerCm;
	ImpulseNs += Ns;
	Weighted += Where * Ns;
	HelmetNs += bHelmet ? Ns : 0;
}

bool UHitWatch::FBlow::Follow(const FPush& Push, float LeastNs, float DeltaSeconds)
{
	const bool bGoesOn = Hardest.ImpulseNs > 0;
	SinceHeard += DeltaSeconds;
	const float NewNs = FMath::Max3(LeastNs, RecentNs * Harder, SinceHeard < OneBlowSeconds ? HeardNs * MuchHarder : 0.f);
	const bool bGrows = Push.ImpulseNs > (bGoesOn ? Hardest.ImpulseNs : NewNs);
	RecentNs = FMath::Max(Push.ImpulseNs, RecentNs * FMath::Exp(-DeltaSeconds / ForgetSeconds));
	if (bGrows)
	{
		Hardest = Push;
		Since = 0;
		return false;
	}
	Since += DeltaSeconds;
	if (!bGoesOn || (Hardest.ImpulseNs <= LeastNs * Light && Since < WaitSeconds))
	{
		return false;
	}
	HeardNs = Hardest.ImpulseNs;
	SinceHeard = 0;
	return true;
}

void UHitWatch::Watch(AAthlete* Carrier, AAthlete* Defender)
{
	Places.Reset();
	Bodies = FPush();
	BodyBlow = FBlow();
	AAthlete* const Both[2] = {Carrier, Defender};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Ground[Side] = Foot[Side][0] = Foot[Side][1] = FPush();
		GroundBlow[Side] = FBlow();
		OffGround[Side][0] = OffGround[Side][1] = 0; // they start on their feet
		for (int32 Segment = 0; Segment < BodyPlan::Count; ++Segment)
		{
			UPrimitiveComponent* Part = Both[Side]->GetPart(static_cast<BodyPlan::ESegment>(Segment));
			Places.Add(Part, {Side, Segment});
			Part->OnComponentHit.AddUniqueDynamic(this, &UHitWatch::Feel);
		}
	}
}

void UHitWatch::Feel(UPrimitiveComponent* Mine, AActor*, UPrimitiveComponent* Theirs, FVector Impulse, const FHitResult& Hit)
{
	const FPlace* Me = Places.Find(Mine);
	if (!Me || !Theirs)
	{
		return;
	}
	if (const FPlace* Them = Places.Find(Theirs))
	{
		// Both feel the same touch, so listen to one of them.
		if (Me->Side == 0 && Them->Side == 1)
		{
			Bodies.Add(Impulse, Hit.ImpactPoint, Me->Segment == BodyPlan::Head || Them->Segment == BodyPlan::Head);
		}
	}
	else if (!Theirs->IsSimulatingPhysics())
	{
		const bool bLeft = Me->Segment == BodyPlan::FootL;
		if (bLeft || Me->Segment == BodyPlan::FootR)
		{
			Foot[Me->Side][bLeft ? 0 : 1].Add(Impulse, Hit.ImpactPoint, false);
		}
		else
		{
			Ground[Me->Side].Add(Impulse, Hit.ImpactPoint, Me->Segment == BodyPlan::Head);
		}
	}
}

TArray<FHit> UHitWatch::Gather(float DeltaSeconds)
{
	TArray<FHit> Hits;
	auto Report = [&Hits](FHit::EKind Kind, const FPush& Push, int32 Side, float Ago = 0)
	{
		Hits.Add({Kind, Push.Weighted / Push.ImpulseNs, Push.ImpulseNs, Push.HelmetNs > Push.ImpulseNs * 0.4f, Side == 0, Ago});
	};
	auto Listen = [&](FHit::EKind Kind, FBlow& Blow, const FPush& Push, float LeastNs, int32 Side)
	{
		if (Blow.Follow(Push, LeastNs, DeltaSeconds))
		{
			Report(Kind, Blow.Hardest, Side, Blow.Since);
			Blow.Hardest = FPush();
		}
	};
	Listen(FHit::EKind::Body, BodyBlow, Bodies, LeastBodyNs, 0);
	Bodies = FPush();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Listen(FHit::EKind::Fall, GroundBlow[Side], Ground[Side], LeastFallNs, Side);
		Ground[Side] = FPush();
		for (int32 Leg = 0; Leg < 2; ++Leg)
		{
			FPush& Sole = Foot[Side][Leg];
			if (Sole.ImpulseNs > 0)
			{
				if (OffGround[Side][Leg] > LiftedSeconds)
				{
					Report(FHit::EKind::Step, Sole, Side);
				}
				OffGround[Side][Leg] = 0;
			}
			else
			{
				OffGround[Side][Leg] += DeltaSeconds;
			}
			Sole = FPush();
		}
	}
	return Hits;
}
