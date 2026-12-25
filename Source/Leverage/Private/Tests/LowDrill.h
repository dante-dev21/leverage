#pragma once

#include "PairField.h"
#include "SimUnits.h"

#if WITH_DEV_AUTOMATION_TESTS

/** A tackler runs at a carrier, who goes on straight ahead for as long as he can. Used by the test and by the tool that measures. */
struct FLowDrill
{
	static constexpr double Seconds = 3; // after they touch

	struct FResult
	{
		bool bMet = false, bDown = false, bLost = false, bHeld = false;
		double Gained = 0;   // ahead of where they touched, when he goes down or at the end, m
		double Back = 0;     // the furthest behind it, m
		double UpFor = 0;    // after they touched, s
		double Mine = 0, Theirs = 0; // speeds before they touch, m/s
		double Hips = 0;     // height, when they touch, m
		double After = 0;    // his speed half a second later, m/s

		FString Text() const
		{
			return FString::Printf(TEXT("%s met at %.1f and %.1f m/s, hips %.2f, gained %.2f, back %.2f, %s after %.2f s, %.1f m/s after 0.5 s%s%s"), bMet ? TEXT("") : TEXT("NEVER"), Mine, Theirs, Hips, Gained, Back, bDown ? TEXT("DOWN") : TEXT("up"), UpFor, After, bHeld ? TEXT(", held") : TEXT(""), bLost ? TEXT(", LOST BALL") : TEXT(""));
		}
	};

	struct FResults
	{
		int32 Total = 0, Down = 0, Lost = 0, Held = 0;
		double Sum = 0, Squares = 0, Back = 0, UpFor = 0, Mine = 0, Theirs = 0, Hips = 0, After = 0;

		void Add(const FResult& One)
		{
			if (!One.bMet)
			{
				return;
			}
			++Total;
			Down += One.bDown;
			Lost += One.bLost;
			Held += One.bHeld;
			Sum += One.Gained;
			Squares += One.Gained * One.Gained;
			Back += One.Back;
			UpFor += One.UpFor;
			Mine += One.Mine;
			Theirs += One.Theirs;
			Hips += One.Hips;
			After += One.After;
		}

		double Mean() const { return Sum / FMath::Max(1, Total); }
		/** How far the mean can be off by chance, one standard error. */
		double Unsure() const { return Total > 1 ? FMath::Sqrt(FMath::Max(0.0, Squares / Total - Mean() * Mean()) / (Total - 1)) : 0; }

		FString Text() const
		{
			const double N = FMath::Max(1, Total);
			return FString::Printf(TEXT("met at %.1f and %.1f m/s with hips at %.2f m, gained %.2f m (+-%.2f), driven back %.2f m, down %d after %.2f s, held %d, lost the ball %d, of %d, %.1f m/s after 0.5 s"), Mine / N, Theirs / N, Hips / N, Mean(), Unsure(), Back / N, Down, UpFor / N, Held, Lost, Total, After / N);
		}
	};

	/** Every try differs in how far aside the tackler is, how far away he starts, and how long before the hit the carrier gets low. */
	static FResult Run(float Rate, int32 Try, bool bRuns, double SpeedMps, bool bLow)
	{
		const double Aside = -0.25 + 0.1 * (Try % 6);
		const double Early = 0.3 + 0.1 * (Try / 6 % 3);
		const double Apart = (bRuns ? 6.0 : 4.0) + 0.35 * (Try / 6 % 4) + 0.02 * (Try / 24);
		FPairField Pair(Apart, 40 + 15 * (Try % 5), Rate, 0, Aside);
		Pair.HandBall();
		Pair.Run(1);
		const FVector Way = Pair.Direction(180); // where the carrier wants to go
		auto Ahead = [&](const AAthlete* Who) { return FVector::DotProduct(Who->CentreOfMass(), Way) * SimUnits::MPerCm; };
		auto Speed = [&](const AAthlete* Who) { return FVector::DotProduct(Who->CentreOfMassVelocity(), Way) * SimUnits::MPerCm; };
		FResult Result;
		double Met = 0, From = 0;
		const double Limit = Pair.Clock + 6;
		bool bOver = false;
		while (!bOver && Pair.Clock < Limit)
		{
			const FVector To = (Pair.Runner->CentreOfMass() - Pair.Tackler->CentreOfMass()) * SimUnits::MPerCm * FVector(1, 1, 0);
			const double Closing = FMath::Max(0.1, Speed(Pair.Runner) - Speed(Pair.Tackler));
			const double Left = (To.Size() - 0.6) / Closing; // until they touch, s
			FPlayerIntent& Mine = Pair.Runner->Intent;
			FPlayerIntent& His = Pair.Tackler->Intent;
			Mine.Move = bRuns || Result.bMet ? Way : FVector::ZeroVector;
			Mine.PadLevel = bLow && (Result.bMet || Left < Early || Mine.PadLevel > 0) ? 1.f : 0.f;
			const bool bHolds = Pair.Tackler->IsWrapping();
			His.Move = bHolds ? -Way : To.GetSafeNormal() * FMath::Pow(SpeedMps / 7, 1 / 0.75);
			His.PadLevel = bHolds ? 1.f : Left < 0.3 || Result.bMet ? 0.6f : 0.f;
			His.bWrap = Left < 0.45 || Result.bMet;
			if (!Result.bMet)
			{
				Result.Mine = Speed(Pair.Runner);
				Result.Theirs = -Speed(Pair.Tackler);
			}
			Pair.Run(1 / Rate);
			if (!Result.bMet && Pair.Runner->IsInTouch())
			{
				Result.bMet = true;
				Met = Pair.Clock;
				From = Ahead(Pair.Runner);
				Result.Hips = Pair.Runner->GetPart(BodyPlan::Pelvis)->GetComponentLocation().Z * SimUnits::MPerCm;
			}
			if (Result.bMet)
			{
				const double Since = Pair.Clock - Met;
				Result.Gained = Ahead(Pair.Runner) - From;
				Result.Back = FMath::Max(Result.Back, -Result.Gained);
				Result.bHeld |= Pair.Tackler->IsWrapping();
				Result.bLost |= !Pair.Runner->GetBall();
				Result.UpFor = Since;
				Result.After = Since < 0.5 ? Speed(Pair.Runner) : Result.After;
				Result.bDown = Pair.Runner->IsDown();
				bOver = Result.bDown || Since > Seconds;
			}
		}
		return Result;
	}
};

#endif
