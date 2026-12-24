#pragma once

#include "CoreMinimal.h"

/**
 * Every sound of the game, made from noise and dying tones when the game starts. Only numbers go in and out, so that a test
 * can check them on a PC without a sound device. A seed gives the same sound every time.
 */
namespace SoundCraft
{
	inline constexpr int32 Rate = 48000;      // samples a second
	inline constexpr int32 CrowdRate = 24000; // enough for voices far away, and half the work

	/** Samples from -1 to 1, one channel. */
	using FSound = TArray<float>;

	/** Shoulder pads on shoulder pads. Hardness runs from 0 for a bump to 1 for the hardest hit. */
	FSound Pads(int32 Seed, float Hardness);
	/** The shell of a helmet being hit. */
	FSound Helmet(int32 Seed);
	/** A body landing on grass. */
	FSound Fall(int32 Seed);
	/** A cleated shoe on grass. */
	FSound Step(int32 Seed);
	/** The ball hopping on the ground. */
	FSound Bounce(int32 Seed);
	/** The referee's whistle: a pea rattling in a steady tone. */
	FSound Whistle(float Seconds);
	/** People talking in the stands. Loops without a seam, at CrowdRate. */
	FSound Murmur(int32 Seed, float Seconds);
	/** The same people shouting and clapping. Loops without a seam, at CrowdRate. */
	FSound Cheer(int32 Seed, float Seconds);
}
