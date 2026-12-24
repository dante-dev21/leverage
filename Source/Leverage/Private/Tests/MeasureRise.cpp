#include "Athlete.h"
#include "SimUnits.h"
#include "TestField.h"
#include "ToolFile.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	const TCHAR* const Ways[] = {TEXT("front"), TEXT("back"), TEXT("left"), TEXT("right")};
	constexpr double WayDeg[] = {0, 180, -90, 90};

	/** One athlete who is knocked over, standing or running, lies there for a while and then holds a direction key. */
	struct FRiseDrill
	{
		FTestField Field;
		FRandomStream Random;
		AAthlete* Athlete;
		float Rate;
		FRotator Facing;
		double Clock = 0;
		double MostHelp = 0;
		double PushOnceUp = 0; // help that he gets as soon as he is up again, N
		double TurnOnceUp = 0; // and N·m
		bool bFell = false;
		TArray<FString> Lines;

		/** Every try has its own direction, speed, shove and time on the ground. */
		FRiseDrill(float InRate, int32 Way, int32 Try) : Random(Try * 4 + Way), Rate(InRate), Facing(0, Random.FRandRange(-180.f, 180.f), 0)
		{
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Facing);
			const bool bRun = Random.FRand() < 0.5f;
			Run(Random.FRandRange(0.9f, 1.6f));
			if (bRun)
			{
				Athlete->Intent.Move = Direction(0);
				Run(Random.FRandRange(1.f, 2.f));
			}
			Athlete->Shove(Direction(WayDeg[Way] + Random.FRandRange(-20.f, 20.f)), Random.FRandRange(230.f, 300.f));
			bFell = Run(2, [&] { return !Athlete->IsUp(); });
			if (!bRun)
			{
				Run(Random.FRandRange(0.f, 2.5f));
			}
			// From here on he wants to get up.
			Athlete->Intent.Move = Direction(Random.FRandRange(-180.f, 180.f));
			Clock = 0;
			PushOnceUp = TurnOnceUp = 0;
			Lines.Reset();
		}

		FVector Direction(double Degrees) const { return FRotator(0, Facing.Yaw + Degrees, 0).Vector(); }

		void Record()
		{
			FString Line = FString::Printf(TEXT("%.4f,%d"), Clock, Athlete->IsUp());
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FTransform Part = Athlete->GetPart(static_cast<ESegment>(Index))->GetComponentTransform();
				const FVector P = Part.GetLocation() * SimUnits::MPerCm;
				const FQuat Q = Part.GetRotation();
				Line += FString::Printf(TEXT(",%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f"), P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W);
			}
			Lines.Add(Line);
		}

		bool Run(double Seconds, TFunctionRef<bool()> Until = [] { return false; })
		{
			for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * Rate); ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				Clock += 1.0 / Rate;
				MostHelp = FMath::Max(MostHelp, Athlete->IsUp() ? 0 : Athlete->HelpForceN().Size() + Athlete->HelpTorqueNm().Size());
				PushOnceUp = FMath::Max(PushOnceUp, Athlete->IsUp() ? Athlete->HelpForceN().Size() : 0);
				TurnOnceUp = FMath::Max(TurnOnceUp, Athlete->IsUp() ? Athlete->HelpTorqueNm().Size() : 0);
				Record();
				if (Until())
				{
					return true;
				}
			}
			return false;
		}
	};

	void MeasureRise(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60.f;
		const int32 Tries = Args.Num() > 1 ? FMath::Max(1, FCString::Atoi(*Args[1])) : 10;
		const int32 First = Args.Num() > 2 && Args[2].IsNumeric() ? FCString::Atoi(*Args[2]) : 0;
		TArray<double> All;
		int32 Falls = 0;
		double MostHelp = 0, PushOnceUp = 0, TurnOnceUp = 0;
		for (int32 Way = 0; Way < 4; ++Way)
		{
			FString Line;
			int32 Fell = 0, Up = 0;
			for (int32 Try = First; Try < First + Tries; ++Try)
			{
				FRiseDrill Drill(Rate, Way, Try);
				if (!Drill.bFell)
				{
					Line += TEXT(" stood");
					continue;
				}
				++Fell;
				if (!Drill.Run(8, [&] { return Drill.Athlete->IsUp(); }))
				{
					Line += TEXT(" -");
				}
				else
				{
					const double Took = Drill.Clock;
					const bool bAgain = Drill.Run(1.5, [&] { return !Drill.Athlete->IsUp(); });
					Line += FString::Printf(TEXT(" %.1f%s"), Took, bAgain ? TEXT("x") : TEXT(""));
					if (!bAgain)
					{
						All.Add(Took);
						Up += Took <= 5;
					}
				}
				MostHelp = FMath::Max(MostHelp, Drill.MostHelp);
				PushOnceUp = FMath::Max(PushOnceUp, Drill.PushOnceUp);
				TurnOnceUp = FMath::Max(TurnOnceUp, Drill.TurnOnceUp);
			}
			Falls += Fell;
			UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps %s: %d of %d up within 5 s |%s"), Rate, Ways[Way], Up, Fell, *Line);
		}
		All.Sort();
		int32 In3 = 0, In5 = 0;
		for (const double Took : All)
		{
			In3 += Took <= 3;
			In5 += Took <= 5;
		}
		UE_LOG(LogTemp, Display, TEXT("MEASURE %.0f fps all: of %d falls %d up within 3 s, %d within 5 s, %d within 8 s, middle %.1f s, most help while down %.1f, and in the 1.5 s after he is up %.0f N and %.0f Nm"), Rate, Falls, In3, In5, All.Num(), All.IsEmpty() ? 0.0 : All[All.Num() / 2], MostHelp, PushOnceUp, TurnOnceUp);
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	void TraceRise(const TArray<FString>& Args)
	{
		int32 Way = 0;
		while (Args.Num() > 2 && Way < 4 && Args[0] != Ways[Way])
		{
			++Way;
		}
		if (Args.Num() < 3 || Way == 4)
		{
			UE_LOG(LogTemp, Display, TEXT("lev.TraceRise <front|back|left|right> <try> <file> [frames per second] [quit]"));
			return;
		}
		FRiseDrill Drill(Args.Num() > 3 && Args[3].IsNumeric() ? FCString::Atof(*Args[3]) : 60.f, Way, FCString::Atoi(*Args[1]));
		Drill.Run(8);
		const FString File = ToolFile(Args[2]);
		FFileHelper::SaveStringArrayToFile(Drill.Lines, *File);
		UE_LOG(LogTemp, Display, TEXT("MEASURE wrote %d frames to %s"), Drill.Lines.Num(), *File);
		if (Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureCommand(TEXT("lev.MeasureRise"), TEXT("lev.MeasureRise <frames per second> <tries> [first try] [quit]: knocks an athlete over in four directions and logs after how many seconds he is up. An x means that he fell again at once."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureRise));
	FAutoConsoleCommand TraceCommand(TEXT("lev.TraceRise"), TEXT("lev.TraceRise <front|back|left|right> <try> <file> [frames per second] [quit]: records one of those tries."), FConsoleCommandWithArgsDelegate::CreateStatic(&TraceRise));
}

#endif
