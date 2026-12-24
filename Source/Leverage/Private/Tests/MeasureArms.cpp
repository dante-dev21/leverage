#include "PairField.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Measures the tables about the ball and the wrap in docs/PHYSICS.md: how often shoves cost the ball, and what comes of running into a carrier. */
	void MeasureArms(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60;
		const FString What = Args.Num() > 1 ? Args[1] : FString();
		for (const float Ns : What == TEXT("tackle") ? TArray<float>() : TArray<float>{60, 120, 180, 250, 350})
		{
			int32 Lost = 0, LostUp = 0, Fell = 0, Total = 0;
			for (int32 Degrees = 0; Degrees < 360; Degrees += 45)
			{
				for (const bool bLeft : {false, true})
				{
					FPairField Pair(8, 40, Rate);
					Pair.HandBall(bLeft);
					Pair.Run(1);
					Pair.Runner->Shove(Pair.Direction(Degrees), Ns);
					bool bLostUp = false;
					Pair.Run(3, [&] { bLostUp |= !Pair.Runner->GetBall() && Pair.Runner->IsUp(); });
					++Total;
					Lost += !Pair.Runner->GetBall();
					LostUp += bLostUp;
					Fell += !Pair.Runner->IsUp();
				}
			}
			UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, carrier shoved %.0f Ns: fell %d, lost the ball %d (%d before falling) of %d"), Rate, Ns, Fell, Lost, LostUp, Total);
		}
		for (const float Ns : What == TEXT("carry") ? TArray<float>() : TArray<float>{100, 200, 300, 400})
		{
			int32 Lost = 0, Down = 0, Wrapped = 0, Both = 0, Total = 0;
			for (const double Turn : {0.0, 60.0, -60.0, 180.0})
			{
				for (const double Aside : {-0.15, 0.0, 0.15})
				{
					FPairField Pair(1.3, 40, Rate, Turn, Aside);
					Pair.HandBall();
					Pair.Run(1);
					Pair.Tackler->Intent.bWrap = true;
					Pair.Tackler->Shove(Pair.Direction(0), Ns);
					int32 Most = 0;
					Pair.Run(3, [&] { Most = FMath::Max(Most, Pair.Tackler->HandsHolding()); });
					++Total;
					Wrapped += Most > 0;
					Both += Most > 1;
					Lost += !Pair.Runner->GetBall();
					Down += !Pair.Runner->IsUp();
				}
			}
			UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, tackler thrown in at %.1f m/s: got hold %d (both hands %d), carrier down %d, lost the ball %d of %d"), Rate, Ns / 100, Wrapped, Both, Down, Lost, Total);
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureArmsCommand(TEXT("lev.MeasureArms"), TEXT("lev.MeasureArms <frames per second> [carry|tackle] [quit]: how well the arms keep the ball and hold on."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureArms));
}

#endif
