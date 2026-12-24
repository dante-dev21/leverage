#include "Athlete.h"
#include "TestField.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Measures the shove table in docs/PHYSICS.md. Shoves start at several moments, because one lucky moment proves little.
	void MeasureShoves(const TArray<FString>& Args)
	{
		if (Args.Num() < 2)
		{
			UE_LOG(LogTemp, Display, TEXT("lev.Measure <frames per second> <newton seconds> [more newton seconds] [quit]"));
			return;
		}
		const float Rate = FMath::Max(5.f, FCString::Atof(*Args[0]));
		const TCHAR* Names[] = {TEXT("forward"), TEXT("right"), TEXT("backward"), TEXT("left")};
		int32 Fell = 0;
		int32 Total = 0;
		for (int32 Direction = 0; Direction < 4; ++Direction)
		{
			FString Line;
			for (int32 Arg = 1; Arg < Args.Num() && Args[Arg] != TEXT("quit"); ++Arg)
			{
				Line += FString::Printf(TEXT("  %s:"), *Args[Arg]);
				for (const float Wait : {1.f, 1.5f, 2.2f, 3.1f})
				{
					FTestField Field;
					AAthlete* Athlete = Field.World->SpawnActor<AAthlete>(FVector(0, 0, 102.5), FRotator::ZeroRotator);
					auto Run = [&](float Seconds)
					{
						for (int32 Frame = 0; Frame < Seconds * Rate; ++Frame)
						{
							Field.World->Tick(LEVELTICK_All, 1.f / Rate);
							++GFrameCounter;
						}
					};
					Run(Wait);
					Athlete->Shove(FRotator(0, 90 * Direction, 0).Vector(), FCString::Atof(*Args[Arg]));
					Run(3.f);
					Fell += !Athlete->IsUp();
					++Total;
					Line += Athlete->IsUp() ? FString::Printf(TEXT(" %d"), Athlete->StepsTaken()) : TEXT(" x");
				}
			}
			UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps %s%s"), Rate, Names[Direction], *Line);
		}
		UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps fell %d of %d. Numbers are steps taken, x is a fall"), Rate, Fell, Total);
		if (Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureCommand(TEXT("lev.Measure"), TEXT("Shoves the jointed athlete at several strengths and logs whether it stays up."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureShoves));
}

#endif
