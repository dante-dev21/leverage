#include "PairField.h"
#include "OneOnOneBrain.h"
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
		for (const double Apart : {1.2, 1.35})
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
	FTries Chase(float Rate, double AheadM, double SideM, bool bStiffArm)
	{
		FTries Tries;
		for (int32 Seed = 1; Seed <= 10; ++Seed)
		{
			FPairField Pair(0, 0, Rate, 180, 0);
			const FVector Start = Pair.Runner->GetActorLocation();
			Pair.Tackler->Destroy();
			Pair.Tackler = Pair.Field.World->SpawnActor<AAthlete>(Start + FVector(AheadM, SideM + 0.05 * (Seed - 5), 0) * SimUnits::CmPerM, FRotator(0, SideM > 0 ? -90 : 90, 0));
			Pair.HandBall();
			Pair.Run(1);
			FOneOnOneBrain Brain(Seed);
			auto Place = [&](const AAthlete* Who) { return FVector2D(Who->CentreOfMass()) * SimUnits::MPerCm; };
			auto Speed = [&](const AAthlete* Who) { return FVector2D(Who->CentreOfMassVelocity()) * SimUnits::MPerCm; };
			double Ran = 0;
			auto Steer = [&]
			{
				// Where he goes down the ball is dead, also when he gets up again.
				Ran = Pair.Runner->IsDown() ? Ran : (Pair.Runner->CentreOfMass().X - Start.X) * SimUnits::MPerCm;
				Pair.Runner->Intent.Move = FVector(1, 0, 0);
				Pair.Runner->Intent.bStiffArm = bStiffArm && FVector2D::Distance(Place(Pair.Runner), Place(Pair.Tackler)) < 2.5;
				Pair.Tackler->Intent = Brain.Defend({Place(Pair.Tackler), Speed(Pair.Tackler), Place(Pair.Runner), Speed(Pair.Runner), Pair.Tackler->IsWrapping()}, 1 / Pair.Rate);
			};
			Tries.Add(Pair, 4, Steer);
			Tries.Metres += Ran;
		}
		return Tries;
	}

	/** What the stiff arm is worth: the same tacklers against a carrier with and without it. */
	void MeasureStiffArm(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60;
		const FString What = Args.Num() > 1 ? Args[1] : FString();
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
		if (What == TEXT("run"))
		{
			for (const double Ahead : {5.0, 3.5, 2.5, 2.0})
			{
				for (const double Side : {-2.5, 2.5})
				{
					for (const bool bStiffArm : {false, true})
					{
						const FTries Tries = Chase(Rate, Ahead, Side, bStiffArm);
						UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, chased from %.1f m ahead on the %s side, %s: %s, carried %.1f m"), Rate, Ahead, Side < 0 ? TEXT("free") : TEXT("ball"), bStiffArm ? TEXT("STIFF ARM") : TEXT("nothing  "), *Tries.Text(), Tries.Metres / Tries.Total);
					}
				}
			}
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureStiffArmCommand(TEXT("lev.MeasureStiffArm"), TEXT("lev.MeasureStiffArm <frames per second> <front|free|ball|low|run> [quit]: tacklers against a carrier with and without the stiff arm."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureStiffArm));
}

#endif
