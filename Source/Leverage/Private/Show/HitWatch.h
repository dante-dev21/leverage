#pragma once

#include "CoreMinimal.h"
#include "HitWatch.generated.h"

class AAthlete;
struct FHitResult;

/** One moment of contact, with the push that physics worked out for it. */
struct FHit
{
	enum class EKind : uint8 { Body, Fall, Step }; // on each other, on the ground, with a foot
	EKind Kind;
	FVector Where; // cm
	float ImpulseNs;
	bool bHelmet = false;
	bool bByCarrier = false;
};

/** Listens to what two athletes touch and tells blows from contact that merely goes on. It never touches anything itself. */
UCLASS()
class UHitWatch : public UObject
{
	GENERATED_BODY()

public:
	/** The first of them is the ball carrier. */
	void Watch(AAthlete* Carrier, AAthlete* Defender);
	/** What began in the last frame. Call it once a frame, after physics. */
	TArray<FHit> Gather(float DeltaSeconds);

private:
	struct FPush
	{
		float ImpulseNs = 0;
		FVector Weighted = FVector::ZeroVector;
		float HelmetNs = 0;

		void Add(const FVector& Impulse, const FVector& Where, bool bHelmet);
	};
	/** Tells a new blow from a push that goes on. */
	struct FBlow
	{
		float RecentNs = 0;
		bool Begins(float ImpulseNs, float LeastNs, float DeltaSeconds);
	};
	struct FPlace
	{
		int32 Side;
		int32 Segment;
	};

	UFUNCTION() void Feel(UPrimitiveComponent* Mine, AActor* Touched, UPrimitiveComponent* Theirs, FVector Impulse, const FHitResult& Hit);

	TMap<TWeakObjectPtr<UPrimitiveComponent>, FPlace> Places;
	FPush Bodies;
	FPush Ground[2];
	FPush Foot[2][2];
	FBlow BodyBlow;
	FBlow GroundBlow[2];
	float OffGround[2][2] = {};
};
