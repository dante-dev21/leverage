#pragma once

#include "CoreMinimal.h"
#include "MatchSound.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundWavePCMBuffer;

enum class ENoise : uint8 { SoftPads, HardPads, Helmet, Fall, Step, Bounce, Whistle, Chirp, Murmur, Cheer, Count };

/**
 * Plays the sounds of SoundCraft at places in the world. Without a sound device, or with -nosound, it makes and plays nothing.
 * The sounds are made once on another thread, so the first second of the game is silent instead of late.
 */
UCLASS()
class UMatchSound : public UObject
{
	GENERATED_BODY()

public:
	void Open();
	void Play(ENoise Noise, const FVector& Where, float Volume, float Pitch = 1.f);
	/** How the crowd feels, from 0 for quiet talk to 1 for everyone on their feet. Call it every frame. */
	void Crowd(float Excitement);
	/** Of the whole game. Zero when it is switched off. */
	void SetVolume(float Volume) { Master = Volume; }
	/** Whether there is a device to play on. */
	bool CanPlay() const;

private:
	void OpenCrowd();

	UPROPERTY() TObjectPtr<USoundAttenuation> Near;
	UPROPERTY() TObjectPtr<USoundAttenuation> Stands;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Murmurs;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Cheers;
	FRandomStream Random;
	int32 LastTake[static_cast<int32>(ENoise::Count)] = {};
	float Master = 1.f;
};
