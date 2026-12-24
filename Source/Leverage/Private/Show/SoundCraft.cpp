#include "Show/SoundCraft.h"

using namespace SoundCraft;

namespace
{
	constexpr float Loudest = 0.89f; // leaves room, so that no sample is ever cut off

	/** Lets through what lies around one pitch, or below or above it. */
	struct FFilter
	{
		float A0 = 1, A1 = 0, A2 = 0, B1 = 0, B2 = 0;
		float X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;

		static FFilter Low(float Hz, int32 SampleRate, float Q = 0.707f) { return Make(Hz, SampleRate, Q, 0); }
		static FFilter High(float Hz, int32 SampleRate, float Q = 0.707f) { return Make(Hz, SampleRate, Q, 1); }
		static FFilter Band(float Hz, int32 SampleRate, float Q) { return Make(Hz, SampleRate, Q, 2); }

		float Pass(float X)
		{
			const float Y = A0 * X + A1 * X1 + A2 * X2 - B1 * Y1 - B2 * Y2;
			X2 = X1;
			X1 = X;
			Y2 = Y1;
			Y1 = Y;
			return Y;
		}

		/** Changes the pitch without losing what is ringing. */
		void Tune(const FFilter& To)
		{
			A0 = To.A0;
			A1 = To.A1;
			A2 = To.A2;
			B1 = To.B1;
			B2 = To.B2;
		}

	private:
		static FFilter Make(float Hz, int32 SampleRate, float Q, int32 Kind)
		{
			const float Turn = UE_TWO_PI * FMath::Min(Hz, SampleRate * 0.45f) / SampleRate;
			const float Cos = FMath::Cos(Turn);
			const float Alpha = FMath::Sin(Turn) / (2 * Q);
			const float Scale = 1 / (1 + Alpha);
			FFilter Filter;
			Filter.B1 = -2 * Cos * Scale;
			Filter.B2 = (1 - Alpha) * Scale;
			if (Kind == 2)
			{
				Filter.A0 = Alpha * Scale;
				Filter.A2 = -Filter.A0;
				return Filter;
			}
			const float Side = Kind == 0 ? 1 - Cos : 1 + Cos;
			Filter.A0 = Filter.A2 = Side * 0.5f * Scale;
			Filter.A1 = (Kind == 0 ? Side : -Side) * Scale;
			return Filter;
		}
	};

	FSound Silence(float Seconds, int32 SampleRate = Rate)
	{
		FSound Sound;
		Sound.SetNumZeroed(FMath::RoundToInt(Seconds * SampleRate));
		return Sound;
	}

	/** A tone that dies away, sliding from one pitch to another while it does. */
	void AddTone(FSound& Sound, float Start, float FromHz, float ToHz, float DecaySeconds, float Gain)
	{
		constexpr float Attack = 0.0006f;
		double Phase = 0;
		for (int32 Index = FMath::RoundToInt(Start * Rate); Index < Sound.Num(); ++Index)
		{
			const float Time = static_cast<float>(Index) / Rate - Start;
			const float Fade = FMath::Exp(-Time / DecaySeconds);
			Phase += (ToHz + (FromHz - ToHz) * Fade) / Rate;
			Sound[Index] += Gain * Fade * FMath::Min(1.f, Time / Attack) * FMath::Sin(UE_TWO_PI * FMath::Frac(Phase));
		}
	}

	/** Noise between two pitches that swells and dies away. */
	void AddNoise(FSound& Sound, FRandomStream& Random, float Start, float AttackSeconds, float DecaySeconds, float LowHz, float HighHz, float Gain)
	{
		FFilter Under = FFilter::High(LowHz, Rate);
		FFilter Over = FFilter::Low(HighHz, Rate);
		for (int32 Index = FMath::RoundToInt(Start * Rate); Index < Sound.Num(); ++Index)
		{
			const float Time = static_cast<float>(Index) / Rate - Start;
			const float Swell = FMath::Min(1.f, Time / AttackSeconds) * FMath::Exp(-FMath::Max(0.f, Time - AttackSeconds) / DecaySeconds);
			Sound[Index] += Gain * Swell * Over.Pass(Under.Pass(Random.FRandRange(-1.f, 1.f)));
		}
	}

	/** Buckles, straps and shells knocking against each other for a moment after a hit. */
	void AddRattle(FSound& Sound, FRandomStream& Random, float Start, float Seconds, int32 Count, float Gain)
	{
		for (int32 Knock = 0; Knock < Count; ++Knock)
		{
			const float Late = Random.FRand();
			const float Hz = Random.FRandRange(900.f, 2600.f);
			AddTone(Sound, Start + Late * Seconds, Hz, Hz * 0.97f, Random.FRandRange(0.003f, 0.009f), Gain * (1 - Late) * Random.FRandRange(0.4f, 1.f));
		}
	}

	/** Rounds off peaks the way thick plastic and an ear do. */
	void Squash(FSound& Sound, float Drive)
	{
		for (float& Sample : Sound)
		{
			Sample = FMath::Tanh(Sample * Drive);
		}
	}

	void SetLoudness(FSound& Sound)
	{
		float Peak = 0;
		for (const float Sample : Sound)
		{
			Peak = FMath::Max(Peak, FMath::Abs(Sample));
		}
		for (float& Sample : Sound)
		{
			Sample *= Loudest / FMath::Max(Peak, UE_SMALL_NUMBER);
		}
	}

	/** Takes out the rumble nobody hears, and starts and ends at nothing so that it does not click. */
	FSound Finish(FSound&& Sound)
	{
		constexpr float InSeconds = 0.0005f;
		constexpr float OutSeconds = 0.02f;
		FFilter Rumble = FFilter::High(28.f, Rate);
		for (int32 Index = 0; Index < Sound.Num(); ++Index)
		{
			const float In = static_cast<float>(Index) / (InSeconds * Rate);
			const float Out = static_cast<float>(Sound.Num() - 1 - Index) / (OutSeconds * Rate);
			Sound[Index] = Rumble.Pass(Sound[Index]) * FMath::Min3(1.f, In, Out);
		}
		SetLoudness(Sound);
		return MoveTemp(Sound);
	}

	/** Lays the end of a sound over its beginning, so that it can go round and round. */
	FSound Loop(FSound&& Sound, float OverlapSeconds)
	{
		const int32 Overlap = FMath::RoundToInt(OverlapSeconds * CrowdRate);
		const int32 Length = Sound.Num() - Overlap;
		for (int32 Index = 0; Index < Overlap; ++Index)
		{
			// Unrelated sounds add up like the sides of a right angle, so that is how they swap places.
			const float Angle = UE_HALF_PI * Index / Overlap;
			Sound[Index] = Sound[Index] * FMath::Sin(Angle) + Sound[Length + Index] * FMath::Cos(Angle);
		}
		Sound.SetNum(Length);
		SetLoudness(Sound);
		return MoveTemp(Sound);
	}

	/** Where the throat and mouth ring for a vowel, Hz. */
	struct FVowel
	{
		float Hz[3];
	};
	constexpr FVowel Vowels[] = {{{730, 1090, 2440}}, {{570, 840, 2410}}, {{530, 1840, 2480}}, {{300, 870, 2240}}, {{640, 1190, 2390}}, {{440, 1020, 2240}}};

	/** One person: a buzzing throat behind a mouth that changes shape with every syllable. */
	struct FVoice
	{
		FRandomStream Random;
		float PitchHz;
		bool bShouting;
		float Gain;
		float Phase = 0;
		float Loud = 0;
		float LoudTo = 0;
		float Slide = 0; // of the pitch during this syllable
		float Pitch = 0;
		int32 Left = 0;  // samples of this syllable
		FFilter Mouth[3];

		FVoice(int32 Seed, bool bInShouting) : Random(Seed), bShouting(bInShouting)
		{
			PitchHz = Random.FRand() < 0.6f ? Random.FRandRange(95.f, 150.f) : Random.FRandRange(170.f, 240.f);
			PitchHz *= bShouting ? 1.9f : 1.f;
			Gain = Random.FRandRange(0.35f, 1.f);
			Left = Random.RandRange(1, CrowdRate);
		}

		void Syllable()
		{
			const bool bPause = Random.FRand() < (bShouting ? 0.3f : 0.4f);
			const float Seconds = bShouting ? Random.FRandRange(0.35f, 1.3f) : Random.FRandRange(0.09f, 0.26f);
			Left = FMath::RoundToInt((bPause ? Seconds * 1.5f : Seconds) * CrowdRate);
			LoudTo = bPause ? 0.f : Random.FRandRange(0.4f, 1.f);
			Pitch = PitchHz * Random.FRandRange(0.88f, 1.2f);
			Slide = Pitch * (bShouting ? Random.FRandRange(-0.3f, 0.35f) : Random.FRandRange(-0.25f, 0.1f)) / Left;
			const FVowel& Vowel = Vowels[bShouting ? Random.RandRange(0, 1) : Random.RandHelper(UE_ARRAY_COUNT(Vowels))];
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Mouth[Index].Tune(FFilter::Band(Vowel.Hz[Index] * Random.FRandRange(0.92f, 1.1f), CrowdRate, 5.f + Index * 2));
			}
		}

		float Next()
		{
			if (--Left <= 0)
			{
				Syllable();
			}
			Loud += (LoudTo - Loud) * (bShouting ? 0.0012f : 0.003f);
			Pitch += Slide;
			Phase += Pitch / CrowdRate;
			Phase -= FMath::FloorToFloat(Phase);
			// The throat opens slowly and snaps shut, and some breath always gets through.
			const float Throat = Phase * Phase * (3 - 4 * Phase) + Random.FRandRange(-0.12f, 0.12f);
			return Gain * Loud * (Mouth[0].Pass(Throat) + 0.55f * Mouth[1].Pass(Throat) + 0.22f * Mouth[2].Pass(Throat));
		}
	};

	/** Many voices at once, seen from the field. Distance takes the top off, and the stands answer a little later. */
	FSound Crowd(int32 Seed, float Seconds, int32 People, bool bShouting)
	{
		constexpr float OverlapSeconds = 1.f;
		FSound Sound = Silence(Seconds + OverlapSeconds, CrowdRate);
		for (int32 Person = 0; Person < People; ++Person)
		{
			FVoice Voice(Seed * 1000 + Person, bShouting);
			for (float& Sample : Sound)
			{
				Sample += Voice.Next();
			}
		}
		FFilter Air = FFilter::Low(bShouting ? 3800.f : 2200.f, CrowdRate);
		FFilter Rumble = FFilter::High(130.f, CrowdRate);
		for (float& Sample : Sound)
		{
			Sample = Rumble.Pass(Air.Pass(Sample));
		}
		constexpr float EchoSeconds[] = {0.043f, 0.071f, 0.113f};
		constexpr float EchoGain[] = {0.45f, 0.35f, 0.25f};
		for (int32 Echo = 0; Echo < 3; ++Echo)
		{
			const int32 Late = FMath::RoundToInt(EchoSeconds[Echo] * CrowdRate);
			for (int32 Index = Late; Index < Sound.Num(); ++Index)
			{
				Sound[Index] += Sound[Index - Late] * EchoGain[Echo] * 0.5f;
			}
		}
		return Sound;
	}
}

FSound SoundCraft::Pads(int32 Seed, float Hardness)
{
	FRandomStream Random(Seed);
	FSound Sound = Silence(FMath::Lerp(0.22f, 0.45f, Hardness));
	// Two bodies stopping each other: low, soft and longer the harder they meet.
	const float Weight = Random.FRandRange(0.92f, 1.08f);
	AddTone(Sound, 0, 150 * Weight, 62 * Weight, FMath::Lerp(0.035f, 0.075f, Hardness), 1.f);
	AddNoise(Sound, Random, 0, 0.002f, FMath::Lerp(0.02f, 0.045f, Hardness), 60, 520, 1.5f);
	// Plastic on plastic: a crack and a few short tones that do not belong together.
	const float Crack = FMath::Lerp(0.15f, 0.75f, Hardness);
	AddNoise(Sound, Random, 0, 0.0008f, 0.006f, 1100, 5200, Crack * 1.3f);
	for (const float Hz : {430.f, 710.f, 1180.f, 1730.f, 2510.f})
	{
		const float Shell = Hz * Random.FRandRange(0.88f, 1.12f);
		AddTone(Sound, Random.FRandRange(0.f, 0.002f), Shell, Shell * 0.95f, 14.f / Shell, Crack * 0.38f * Random.FRandRange(0.5f, 1.f));
	}
	if (Hardness > 0.4f)
	{
		// The second shoulder arrives a moment after the first.
		const float Second = Random.FRandRange(0.014f, 0.028f);
		AddTone(Sound, Second, 130 * Weight, 58 * Weight, 0.05f, 0.5f * Hardness);
		AddNoise(Sound, Random, Second, 0.001f, 0.007f, 900, 4200, Crack * 0.7f);
	}
	AddRattle(Sound, Random, 0.03f, 0.12f, FMath::RoundToInt(3 + 7 * Hardness), 0.09f * Hardness);
	Squash(Sound, FMath::Lerp(0.8f, 1.5f, Hardness));
	return Finish(MoveTemp(Sound));
}

FSound SoundCraft::Helmet(int32 Seed)
{
	FRandomStream Random(Seed);
	FSound Sound = Silence(0.24f);
	AddNoise(Sound, Random, 0, 0.0006f, 0.004f, 1500, 6500, 1.f);
	AddTone(Sound, 0, 210, 120, 0.03f, 0.55f);
	const float Size = Random.FRandRange(0.94f, 1.06f);
	for (const float Hz : {620.f, 1040.f, 1490.f, 2230.f, 3150.f})
	{
		const float Shell = Hz * Size * Random.FRandRange(0.96f, 1.04f);
		AddTone(Sound, 0, Shell, Shell * 0.985f, 22.f / Shell, 0.5f * Random.FRandRange(0.6f, 1.f));
	}
	AddRattle(Sound, Random, 0.02f, 0.07f, 4, 0.12f);
	Squash(Sound, 1.1f);
	return Finish(MoveTemp(Sound));
}

FSound SoundCraft::Fall(int32 Seed)
{
	FRandomStream Random(Seed);
	FSound Sound = Silence(0.55f);
	AddTone(Sound, 0, 115, 48, 0.09f, 1.f);
	AddNoise(Sound, Random, 0, 0.004f, 0.06f, 50, 380, 1.6f);
	AddNoise(Sound, Random, 0.005f, 0.012f, 0.09f, 900, 5200, 0.16f); // sliding over the grass
	AddTone(Sound, Random.FRandRange(0.04f, 0.08f), 95, 50, 0.06f, 0.4f); // the rest of him lands
	AddRattle(Sound, Random, 0.01f, 0.14f, 7, 0.09f);
	Squash(Sound, 1.1f);
	return Finish(MoveTemp(Sound));
}

FSound SoundCraft::Step(int32 Seed)
{
	FRandomStream Random(Seed);
	FSound Sound = Silence(0.17f);
	AddTone(Sound, 0, Random.FRandRange(115.f, 135.f), Random.FRandRange(60.f, 72.f), 0.02f, 0.8f);
	AddNoise(Sound, Random, 0, 0.003f, 0.018f, 90, 700, 1.1f);
	// Blades of grass giving way, and once more as the toes push off.
	AddNoise(Sound, Random, 0.002f, 0.006f, Random.FRandRange(0.018f, 0.03f), 1700, 6200, 0.3f);
	AddNoise(Sound, Random, Random.FRandRange(0.045f, 0.065f), 0.012f, 0.02f, 1500, 5200, 0.14f);
	return Finish(MoveTemp(Sound));
}

FSound SoundCraft::Bounce(int32 Seed)
{
	FRandomStream Random(Seed);
	FSound Sound = Silence(0.2f);
	const float Air = Random.FRandRange(0.94f, 1.06f);
	AddTone(Sound, 0, 260 * Air, 190 * Air, 0.03f, 1.f);
	AddTone(Sound, 0, 470 * Air, 410 * Air, 0.014f, 0.45f);
	AddNoise(Sound, Random, 0, 0.001f, 0.008f, 500, 3200, 0.7f);
	return Finish(MoveTemp(Sound));
}

FSound SoundCraft::Whistle(float Seconds)
{
	FRandomStream Random(7);
	FSound Sound = Silence(Seconds);
	FFilter Breath = FFilter::Band(3000, Rate, 2.5f);
	double Tone = 0;
	double Pea = 0;
	for (int32 Index = 0; Index < Sound.Num(); ++Index)
	{
		const float Time = static_cast<float>(Index) / Rate;
		const float Left = Seconds - Time;
		// The breath comes up fast and drops off at the end, and the pitch follows it.
		const float Blow = FMath::Min(1.f, Time / 0.02f) * FMath::Min(1.f, Left / 0.05f);
		Pea += (31 + 9 * Blow + 2 * FMath::Sin(UE_TWO_PI * 2.3f * Time)) / Rate;
		const float Rattle = 0.5f + 0.5f * FMath::Sin(UE_TWO_PI * FMath::Frac(Pea));
		Tone += (2350 + 420 * Blow + 130 * Rattle) / Rate;
		const float Angle = UE_TWO_PI * FMath::Frac(Tone);
		Sound[Index] = Blow * ((0.42f + 0.58f * Rattle) * (FMath::Sin(Angle) + 0.16f * FMath::Sin(2 * Angle) + 0.05f * FMath::Sin(3 * Angle)) + 0.5f * Breath.Pass(Random.FRandRange(-1.f, 1.f)));
	}
	return Finish(MoveTemp(Sound));
}

FSound SoundCraft::Murmur(int32 Seed, float Seconds)
{
	return Loop(Crowd(Seed, Seconds, 45, false), 1.f);
}

FSound SoundCraft::Cheer(int32 Seed, float Seconds)
{
	FSound Sound = Crowd(Seed, Seconds, 60, true);
	// Hands clapping, each its own pair at its own pace.
	FRandomStream Random(Seed);
	FSound Hands;
	Hands.SetNumZeroed(Sound.Num());
	for (int32 Person = 0; Person < 40; ++Person)
	{
		const float Gap = Random.FRandRange(0.17f, 0.27f);
		const float Gain = Random.FRandRange(0.2f, 1.f);
		const float Hz = Random.FRandRange(900.f, 1900.f);
		for (float At = Random.FRand() * Gap; At * CrowdRate < Hands.Num(); At += Gap * Random.FRandRange(0.9f, 1.1f))
		{
			FFilter Palm = FFilter::Band(Hz * Random.FRandRange(0.9f, 1.1f), CrowdRate, 1.6f);
			const int32 First = FMath::RoundToInt(At * CrowdRate);
			for (int32 Index = First; Index < FMath::Min(Hands.Num(), First + CrowdRate / 50); ++Index)
			{
				Hands[Index] += Gain * Palm.Pass(Random.FRandRange(-1.f, 1.f) * FMath::Exp(-(Index - First) / (0.003f * CrowdRate)));
			}
		}
	}
	auto Power = [](const FSound& Of)
	{
		double Sum = 0;
		for (const float Sample : Of)
		{
			Sum += Sample * Sample;
		}
		return FMath::Sqrt(Sum / Of.Num());
	};
	const float Share = 0.4f * Power(Sound) / FMath::Max(Power(Hands), UE_DOUBLE_SMALL_NUMBER);
	for (int32 Index = 0; Index < Sound.Num(); ++Index)
	{
		Sound[Index] += Hands[Index] * Share;
	}
	return Loop(MoveTemp(Sound), 1.f);
}
