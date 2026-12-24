#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Containers/RingBuffer.h"
#include "BodyPlan.h"
#include "Replay.generated.h"

class AAthlete;
class AFootball;
class UAthleteSkin;
class UBoxComponent;
class UCameraComponent;
class UStaticMeshComponent;

/**
 * Remembers the last seconds and shows them again, slowly and from beside the lane. What it shows are copies that cannot touch
 * anything. It only reads the real bodies, and hides them while it plays. To see it, look through this actor.
 */
UCLASS()
class AReplay : public AActor
{
	GENERATED_BODY()

public:
	AReplay();

	/** The copies are moved in this actor's tick, and their skins have to follow after that. */
	void FollowTick(AActor& Mover);
	/** Remembers where every part and the ball are. Call it once a frame, after physics. */
	void Record(const AAthlete* const (&Players)[2], const AFootball* Ball, float DeltaSeconds);
	/** Something worth slowing down for happened some seconds ago. The hardest of them counts, but the older it gets, the less. */
	void Mark(const FVector& Where, float Weight, float Ago = 0);
	/** The play ended just now. Whatever is marked, the replay runs on to this moment, and nothing after it can be marked. */
	void End(const FVector& Where);
	void Forget();

	/** Begins with what led up to the marked moment, or to the end when the two are too far apart to show both. False before the end of a play. */
	bool Start(AAthlete* const (&Players)[2], AFootball* Ball);
	/** Moves the picture on. True in the frame that reaches the marked moment. */
	bool Advance(float DeltaSeconds);
	void Stop();
	bool IsPlaying() const { return bPlaying; }
	bool IsOver() const { return Clock >= To; }
	const FVector& MarkedPlace() const { return MarkedAt; }

	/** Where a copied part is. */
	const UPrimitiveComponent* GetPart(int32 Side, BodyPlan::ESegment Segment) const;

private:
	struct FFrame
	{
		double Time = 0;
		FTransform Parts[2][BodyPlan::Count];
		FTransform Ball;
	};

	bool FindStart();
	float Speed(double Time) const;
	void Show(double Time);
	FVector Focus() const;
	void Aim(float DeltaSeconds);

	TRingBuffer<FFrame> Frames;
	double Now = 0;
	double Marked = -1;
	float MarkedWeight = 0;
	FVector MarkedAt = FVector::ZeroVector;
	double Ended = -1;
	FVector EndedAt = FVector::ZeroVector;

	bool bPlaying = false;
	double Clock = 0; // the recorded time on the screen
	double To = 0;
	float Slowest = 1; // speed around the marked moment
	FVector At = FVector::ZeroVector;
	TWeakObjectPtr<AActor> Hidden[3];

	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Parts; // both bodies, one after the other
	UPROPERTY() TObjectPtr<UAthleteSkin> Skins[2];
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BallCopy;
	UPROPERTY() TObjectPtr<UCameraComponent> Lens;
};
