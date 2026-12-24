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
	float ImpulseNs; // of the frame in which it was hardest
	bool bHelmet = false;
	bool bByCarrier = false;
	float Ago = 0; // seconds since that frame
};

/** Listens to what two athletes touch and tells blows from contact that merely goes on. It never touches anything itself. */
UCLASS()
class UHitWatch : public UObject
{
	GENERATED_BODY()

public:
	/** The first of them is the ball carrier. */
	void Watch(AAthlete* Carrier, AAthlete* Defender);
	/** The blows that have just stopped growing, and the feet that have just come down. Call it once a frame, after physics. */
	TArray<FHit> Gather(float DeltaSeconds);

private:
	struct FPush
	{
		float ImpulseNs = 0;
		FVector Weighted = FVector::ZeroVector;
		float HelmetNs = 0;

		void Add(const FVector& Impulse, const FVector& Where, bool bHelmet);
	};
	/** Tells a new blow from a push that goes on. Pads spread a blow over several frames, so it is followed up to its hardest one. */
	struct FBlow
	{
		FPush Hardest; // empty between blows
		float Since = 0; // that, in seconds
		float RecentNs = 0;
		float HeardNs = 0; // the last one that was reported
		float SinceHeard = 0;
		/** True when nothing harder is to be expected. */
		bool Follow(const FPush& Push, float LeastNs, float DeltaSeconds);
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
