#include "ChaseDrill.h"
#include "PairField.h"
#include "SimUnits.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FTries
	{
		int32 Total = 0;
		int32 Held = 0;
		int32 Down = 0;
		int32 Lost = 0;
		double HeldFor = 0;
		double Nearest = 0;
		double Metres = 0;
		double Squares = 0;
		double ArmFor = 0;

		void Add(FPairField& Pair, double Seconds, TFunctionRef<void()> Steer)
		{
			bool bHeld = false, bDown = false;
			double Near = 100;
			Pair.Run(Seconds, [&]
			{
				Steer();
				const bool bHolds = Pair.Tackler->IsWrapping();
				bHeld |= bHolds;
				bDown |= !Pair.Runner->IsUp();
				HeldFor += bHolds ? 1 / Pair.Rate : 0;
				Near = FMath::Min(Near, FVector::Dist2D(Pair.Runner->CentreOfMass(), Pair.Tackler->CentreOfMass()) * SimUnits::MPerCm);
			});
			++Total;
			Held += bHeld;
			Down += bDown;
			Lost += !Pair.Runner->GetBall();
			Nearest += Near;
		}

		FString Text() const
		{
			return FString::Printf(TEXT("got hold %2d for %.1f s, carrier down %2d, lost the ball %2d of %d, nearest %.2f m"), Held, HeldFor / FMath::Max(1, Held), Down, Lost, Total, Nearest / FMath::Max(1, Total));
		}
	};

	/** Thrown at a standing carrier who looks at him, or has him on one side. */
	FTries Stand(float Rate, float RunnerTurn, float SpeedMps, float PadLevel, bool bStiffArm)
	{
		FTries Tries;
		for (const double Apart : {1.2, 1.25, 1.3, 1.35})
		{
			for (const double Aside : {-0.2, -0.1, 0.0, 0.1, 0.2})
			{
				FPairField Pair(Apart, 40, Rate, RunnerTurn, Aside);
				Pair.HandBall(); // under the right arm, so the left one is free
				Pair.Run(1);
				Pair.Runner->Intent.bStiffArm = bStiffArm;
				Pair.Run(0.25);
				Pair.Tackler->Intent.bWrap = true;
				Pair.Tackler->Intent.PadLevel = PadLevel;
				Pair.Tackler->Shove(Pair.Direction(0), SpeedMps * Pair.Tackler->MassKg);
				Tries.Add(Pair, 3, [] {});
			}
		}
		return Tries;
	}

	/** Chased by the computer's defender while running straight on. SideM is where that one starts, to the right of the carrier. */
	FTries Chase(float Rate, double AheadM, double SideM, int32 Seeds, bool bStiffArm, int32 First = 1)
	{
		FTries Tries;
		for (int32 Seed = First; Seed < First + Seeds; ++Seed)
		{
			const FChaseDrill::FResult One = FChaseDrill::Run(Rate, AheadM, SideM, Seed, bStiffArm);
			++Tries.Total;
			Tries.Held += One.bHeld;
			Tries.Down += One.bDown;
			Tries.Lost += One.bLost;
			Tries.HeldFor += One.HeldFor;
			Tries.Nearest += One.Nearest;
			Tries.Metres += One.Metres;
			Tries.Squares += One.Metres * One.Metres;
			Tries.ArmFor += One.ArmFor;
		}
		return Tries;
	}

	/** Runs about with the ball and nobody near, changing direction all the time. How often he falls within 10 s. */
	int32 Alone(float Rate, int32 Tries, bool bStiffArm)
	{
		int32 Fell = 0;
		for (int32 Seed = 301; Seed < 301 + Tries; ++Seed)
		{
			FRandomStream Random(Seed);
			FPairField Pair(60, Random.FRandRange(-180.f, 180.f), Rate);
			Pair.HandBall();
			Pair.Runner->Intent.bStiffArm = bStiffArm;
			Pair.Run(1);
			while (Pair.Clock < 11 && !Pair.Runner->HasFallen())
			{
				Pair.Runner->Intent.Move = Pair.Direction(Random.FRandRange(-90.f, 90.f)) * (Random.FRand() < 0.15f ? 0 : 1);
				Pair.Run(Random.FRandRange(0.3f, 1.2f));
			}
			Fell += Pair.Runner->HasFallen();
		}
		return Fell;
	}

	/** Chased from eight places, all counted together. */
	void MeasureChases(float Rate, int32 Tries, int32 First)
	{
		for (const bool bStiffArm : {false, true})
		{
			FTries All, Free;
			FString Starts;
			for (const double Side : {-2.5, 2.5})
			{
				for (const double Ahead : {5.0, 3.5, 2.5, 2.0})
				{
					const FTries Of = Chase(Rate, Ahead, Side, Tries, bStiffArm, First);
					Starts += FString::Printf(TEXT(" %s %.1f m %d and %.1f m,"), Side < 0 ? TEXT("free") : TEXT("ball"), Ahead, Of.Down, Of.Metres / Tries);
					for (FTries* Sum : {&All, &Free})
					{
						if (Sum == &All || Side < 0)
						{
							Sum->Total += Of.Total;
							Sum->Held += Of.Held;
							Sum->Down += Of.Down;
							Sum->Metres += Of.Metres;
							Sum->HeldFor += Of.HeldFor;
							Sum->ArmFor += Of.ArmFor;
						}
					}
				}
			}
			UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, chased from eight places, %s: down %d of %d, carried %.1f m. From the free side %d of %d, %.1f m. Got hold %d, for %.2f s, %.2f s of it by an arm. Each:%s"), Rate, bStiffArm ? TEXT("STIFF ARM") : TEXT("nothing  "),
				All.Down, All.Total, All.Metres / All.Total, Free.Down, Free.Total, Free.Metres / Free.Total, All.Held, All.HeldFor / FMath::Max(1, All.Held), All.ArmFor / FMath::Max(1, All.Held), *Starts);
		}
	}

	/** What the stiff arm is worth: the same tacklers against a carrier with and without it. */
	void MeasureStiffArm(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60;
		const FString What = Args.Num() > 1 ? Args[1] : FString();
		const int32 Tries = Args.Num() > 2 && Args[2].IsNumeric() ? FCString::Atoi(*Args[2]) : 0;
		const TPair<const TCHAR*, float> Sides[] = {{TEXT("front"), 0.f}, {TEXT("free"), 90.f}, {TEXT("ball"), -90.f}};
		for (const auto& [Name, Turn] : Sides)
		{
			for (const float PadLevel : {0.f, 1.f})
			{
				if (What != (PadLevel > 0 ? TEXT("low") : Name))
				{
					continue;
				}
				for (const float SpeedMps : {1.f, 2.f, 3.f, 4.f})
				{
					for (const bool bStiffArm : {false, true})
					{
						UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, %s tackler from the %s side at %.0f m/s, %s: %s"), Rate, PadLevel > 0 ? TEXT("low") : TEXT("tall"), Name, SpeedMps, bStiffArm ? TEXT("STIFF ARM") : TEXT("nothing  "), *Stand(Rate, Turn, SpeedMps, PadLevel, bStiffArm).Text());
					}
				}
			}
		}
		if (What == TEXT("alone"))
		{
			const int32 Of = Tries > 0 ? Tries : 60;
			for (const bool bStiffArm : {false, true})
			{
				UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, alone with the ball, changing direction for 10 s, %s: fell in %d of %d"), Rate, bStiffArm ? TEXT("ARM UP ") : TEXT("nothing"), Alone(Rate, Of, bStiffArm), Of);
			}
		}
		if (What == TEXT("mix"))
		{
			MeasureChases(Rate, Tries > 0 ? Tries : 16, Args.Num() > 3 && Args[3].IsNumeric() ? FCString::Atoi(*Args[3]) : 1);
		}
		const bool bBeside = What == TEXT("beside"); // only from where the arm can do something
		if (What == TEXT("run") || bBeside)
		{
			for (const double Ahead : {5.0, 3.5, 2.5, 2.0})
			{
				if (bBeside && Ahead > 3)
				{
					continue;
				}
				for (const double Side : {-2.5, 2.5})
				{
					for (const bool bStiffArm : {false, true})
					{
						const FTries Of = Chase(Rate, Ahead, Side, Tries > 0 ? Tries : 24, bStiffArm);
						const double Mean = Of.Metres / Of.Total;
						const double Unsure = FMath::Sqrt(FMath::Max(0.0, Of.Squares / Of.Total - Mean * Mean) / FMath::Max(1, Of.Total - 1)); // one standard error
						UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, chased from %.1f m ahead on the %s side, %s: %s, carried %.1f m (+-%.1f)"), Rate, Ahead, Side < 0 ? TEXT("free") : TEXT("ball"), bStiffArm ? TEXT("STIFF ARM") : TEXT("nothing  "), *Of.Text(), Mean, Unsure);
					}
				}
			}
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureStiffArmCommand(TEXT("lev.MeasureStiffArm"), TEXT("lev.MeasureStiffArm <frames per second> <front|free|ball|low|run|beside|alone|mix> [tries, for the last four] [first seed, for the last one] [quit]: tacklers against a carrier with and without the stiff arm."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureStiffArm));
}

#endif
