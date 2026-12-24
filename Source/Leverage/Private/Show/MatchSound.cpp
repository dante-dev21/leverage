#include "Show/MatchSound.h"
#include "Show/SoundCraft.h"
#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWavePCMBuffer.h"

namespace
{
	constexpr int32 NoiseCount = static_cast<int32>(ENoise::Count);
	constexpr float LoopSeconds = 9.f;
	constexpr double StandsAsideCm = 4000; // a stand along each side of the lane
	constexpr double StandsAlongCm = 900;
	constexpr double StandsUpCm = 600;

	/** Several takes of each sound, so that no two steps in a row are the same. */
	using FTakes = TArray<SoundCraft::FSound>;

	TArray<FTakes> MakeAll()
	{
		TArray<FTakes> All;
		All.SetNum(NoiseCount);
		auto Make = [&All](ENoise Noise, int32 Takes, TFunctionRef<SoundCraft::FSound(int32)> Craft)
		{
			for (int32 Take = 0; Take < Takes; ++Take)
			{
				All[static_cast<int32>(Noise)].Add(Craft(static_cast<int32>(Noise) * 100 + Take));
			}
		};
		Make(ENoise::SoftPads, 5, [](int32 Seed) { return SoundCraft::Pads(Seed, 0.2f); });
		Make(ENoise::HardPads, 5, [](int32 Seed) { return SoundCraft::Pads(Seed, 0.9f); });
		Make(ENoise::Helmet, 4, SoundCraft::Helmet);
		Make(ENoise::Fall, 4, SoundCraft::Fall);
		Make(ENoise::Step, 8, SoundCraft::Step);
		Make(ENoise::Bounce, 3, SoundCraft::Bounce);
		Make(ENoise::Whistle, 1, [](int32) { return SoundCraft::Whistle(0.75f); });
		Make(ENoise::Chirp, 1, [](int32) { return SoundCraft::Whistle(0.2f); });
		Make(ENoise::Murmur, 1, [](int32 Seed) { return SoundCraft::Murmur(Seed, LoopSeconds); });
		Make(ENoise::Cheer, 1, [](int32 Seed) { return SoundCraft::Cheer(Seed, LoopSeconds); });
		return All;
	}

	/** The finished sounds, shared for as long as the program runs. */
	struct FBank
	{
		TFuture<TArray<FTakes>> Coming;
		TArray<USoundWavePCMBuffer*> Waves[NoiseCount];
		bool bReady = false;

		bool IsReady()
		{
			if (!bReady && Coming.IsValid() && Coming.IsReady())
			{
				const TArray<FTakes> All = Coming.Get();
				Coming.Reset();
				for (int32 Noise = 0; Noise < NoiseCount; ++Noise)
				{
					const bool bCrowd = Noise == static_cast<int32>(ENoise::Murmur) || Noise == static_cast<int32>(ENoise::Cheer);
					for (const SoundCraft::FSound& Sound : All[Noise])
					{
						TArray<int16> Samples;
						Samples.Reserve(Sound.Num());
						for (const float Sample : Sound)
						{
							Samples.Add(static_cast<int16>(FMath::RoundToInt(Sample * MAX_int16)));
						}
						USoundWavePCMBuffer* Wave = NewObject<USoundWavePCMBuffer>();
						Wave->SetPCMData(MoveTemp(Samples), 1, bCrowd ? SoundCraft::CrowdRate : SoundCraft::Rate);
						Wave->bLooping = bCrowd;
						Wave->VirtualizationMode = bCrowd ? EVirtualizationMode::PlayWhenSilent : EVirtualizationMode::Disabled;
						Wave->AddToRoot();
						Waves[Noise].Add(Wave);
					}
				}
				bReady = true;
			}
			return bReady;
		}
	};

	FBank& Bank()
	{
		static FBank Shared;
		return Shared;
	}

	USoundAttenuation* MakeAttenuation(UObject* Outer, bool bFades)
	{
		USoundAttenuation* Made = NewObject<USoundAttenuation>(Outer);
		FSoundAttenuationSettings& Settings = Made->Attenuation;
		Settings.bSpatialize = true;
		Settings.bAttenuate = bFades;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Settings.dBAttenuationAtMax = -60.f;
		Settings.AttenuationShapeExtents = FVector(500, 0, 0); // full strength as far away as the camera is from its player
		Settings.FalloffDistance = 7000.f;
		return Made;
	}
}

bool UMatchSound::CanPlay() const
{
	const UWorld* World = GetWorld();
	return GEngine->UseSound() && World && World->bAllowAudioPlayback && World->GetAudioDeviceRaw();
}

void UMatchSound::Open()
{
	Random.Initialize(static_cast<int32>(FPlatformTime::Cycles()));
	Near = MakeAttenuation(this, true);
	Stands = MakeAttenuation(this, false);
	if (CanPlay() && !Bank().bReady && !Bank().Coming.IsValid())
	{
		Bank().Coming = Async(EAsyncExecution::ThreadPool, MakeAll);
	}
}

void UMatchSound::Play(ENoise Noise, const FVector& Where, float Volume, float Pitch)
{
	if (Master <= 0 || Volume <= 0 || !CanPlay() || !Bank().IsReady())
	{
		return;
	}
	const TArray<USoundWavePCMBuffer*>& Takes = Bank().Waves[static_cast<int32>(Noise)];
	int32& Last = LastTake[static_cast<int32>(Noise)];
	Last = Takes.Num() > 1 ? (Last + 1 + Random.RandHelper(Takes.Num() - 1)) % Takes.Num() : 0;
	UGameplayStatics::PlaySoundAtLocation(this, Takes[Last], Where, Volume * Master, Pitch * Random.FRandRange(0.95f, 1.05f), 0.f, Near);
}

void UMatchSound::OpenCrowd()
{
	for (const int32 Side : {0, 1})
	{
		const FVector Where(StandsAlongCm, Side ? StandsAsideCm : -StandsAsideCm, StandsUpCm);
		// The same people half a loop apart, so that the two sides do not sound alike.
		const float From = Side ? LoopSeconds * 0.5f : 0.f;
		auto Seat = [&](ENoise Noise) { return UGameplayStatics::SpawnSoundAtLocation(this, Bank().Waves[static_cast<int32>(Noise)][0], Where, FRotator::ZeroRotator, 0.f, 1.f, From, Stands, nullptr, false); };
		Murmurs.Add(Seat(ENoise::Murmur));
		Cheers.Add(Seat(ENoise::Cheer));
	}
}

void UMatchSound::Crowd(float Excitement)
{
	if (!CanPlay() || !Bank().IsReady())
	{
		return;
	}
	if (Murmurs.IsEmpty())
	{
		OpenCrowd();
	}
	const float Mood = FMath::Clamp(Excitement, 0.f, 1.f);
	auto SetLoud = [this](const TArray<TObjectPtr<UAudioComponent>>& Seats, float Volume)
	{
		for (UAudioComponent* Seat : Seats)
		{
			if (Seat)
			{
				Seat->SetVolumeMultiplier(Volume * Master);
			}
		}
	};
	SetLoud(Murmurs, FMath::Lerp(0.16f, 0.3f, Mood));
	SetLoud(Cheers, 0.55f * FMath::Pow(Mood, 1.5f));
}
