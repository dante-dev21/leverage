#include "LowDrill.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** What getting low is worth: the same tacklers against a carrier who stays tall and one who gets low shortly before the hit. */
	void MeasureLow(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60;
		const int32 Rounds = Args.Num() > 1 && Args[1].IsNumeric() ? FCString::Atoi(*Args[1]) : 1;
		const bool bEach = Args.Contains(TEXT("each"));
		for (const bool bRuns : {true, false})
		{
			if (Args.Contains(bRuns ? TEXT("stand") : TEXT("run")))
			{
				continue;
			}
			for (const double SpeedMps : {3.0, 4.0})
			{
				for (const bool bLow : {false, true})
				{
					FLowDrill::FResults Results;
					for (int32 Try = 0; Try < 24 * Rounds; ++Try)
					{
						const FLowDrill::FResult One = FLowDrill::Run(Rate, Try, bRuns, SpeedMps, bLow);
						Results.Add(One);
						if (bEach)
						{
							UE_LOG(LogTemp, Display, TEXT("EACH %d: %s"), Try, *One.Text());
						}
					}
					UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps, %s carrier, tackler at %.0f m/s, %s: %s"), Rate, bRuns ? TEXT("running ") : TEXT("standing"), SpeedMps, bLow ? TEXT("LOW ") : TEXT("tall"), *Results.Text());
				}
			}
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureLowCommand(TEXT("lev.MeasureLow"), TEXT("lev.MeasureLow <frames per second> <rounds of 24 tries> [run|stand] [each] [quit]: tacklers against a carrier who stays tall and one who gets low."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureLow));
}

#endif
