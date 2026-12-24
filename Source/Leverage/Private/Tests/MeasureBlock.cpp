// Records and measures two athletes in a block.
#include "PairField.h"
#include "SimUnits.h"
#include "ToolFile.h"
#include "Misc/FileHelper.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	/**
	 * The first one blocks and drives. The other one stands there, holds against it (push) or drives back (drive).
	 * In free the first one moves right, left, forward and back with nobody near, and in side right, left and right again.
	 * Metres along the way the blocker faces.
	 */
	void MeasureBlock(const TArray<FString>& Args)
	{
		if (Args.Num() < 2)
		{
			UE_LOG(LogTemp, Display, TEXT("lev.MeasureBlock <stand|push|drive|free|side> <frames per second> [starts] [blocker's pads] [other's pads] [file without extension] [quit]"));
			return;
		}
		const FString What = Args[0];
		const float Rate = FCString::Atof(*Args[1]);
		const int32 Starts = Args.Num() > 2 && Args[2].IsNumeric() ? FCString::Atoi(*Args[2]) : 1;
		const float Mine = Args.Num() > 3 && Args[3].IsNumeric() ? FCString::Atof(*Args[3]) : 0;
		const float Theirs = Args.Num() > 4 && Args[4].IsNumeric() ? FCString::Atof(*Args[4]) : 0;
		const FString File = Args.Num() > 5 && Args[5] != TEXT("quit") ? Args[5] : FString();
		double Sum = 0;
		int32 MineUp = 0, TheirsUp = 0;
		double Stood[2] = {0, 0};
		for (int32 Start = 0; Start < Starts; ++Start)
		{
			TArray<FString> Lines[2];
			const bool bAlone = What == TEXT("free") || What == TEXT("side");
			FPairField Pair(bAlone ? 2.2 : 1.05, File.IsEmpty() ? 40 + Start * 53.f : 0, Rate);
			AAthlete* Who[2] = {Pair.Tackler, Pair.Runner};
			const FVector Ahead = Pair.Direction(0);
			auto Along = [&](const AAthlete* One) { return FVector::DotProduct(One->CentreOfMass() - FVector(300, -200, 0), Ahead) * SimUnits::MPerCm; };
			int32 Frame = 0;
			double Fell[2] = {-1, -1};
			Pair.Each = [&]
			{
				for (int32 Side = 0; Side < 2; ++Side)
				{
					Fell[Side] = Fell[Side] < 0 && !Who[Side]->IsUp() ? Pair.Clock : Fell[Side];
					FString Line = FString::Printf(TEXT("%.4f,%d"), Pair.Clock, Who[Side]->IsUp());
					for (int32 Index = 0; Index < Count; ++Index)
					{
						const FVector P = Who[Side]->GetPart(static_cast<ESegment>(Index))->GetComponentLocation() * SimUnits::MPerCm;
						const FQuat Q = Who[Side]->GetPart(static_cast<ESegment>(Index))->GetComponentQuat();
						Line += FString::Printf(TEXT(",%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f"), P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W);
					}
					Lines[Side].Add(Line);
				}
				if (Starts == 1 && ++Frame % FMath::RoundToInt(Rate / 5) == 0)
				{
					auto Tell = [&](const AAthlete* One)
					{
						return FString::Printf(TEXT("%s%s%s x %+.2f v %+.2f hip %.2f lean %+.2f %+.2f"), One->IsUp() ? TEXT("up") : TEXT("DOWN"), One->IsBlocking() ? TEXT(" blocks") : TEXT(""), One->IsInTouch() ? TEXT(" touch") : TEXT(""), Along(One),
							FVector::DotProduct(One->CentreOfMassVelocity(), Ahead) * SimUnits::MPerCm, One->GetPart(Pelvis)->GetComponentLocation().Z / 100, FVector::DotProduct(FVector(One->BlockLoad(), 0), Ahead), FVector::DotProduct(FVector(One->BlockLoad(), 0), Pair.Direction(90)));
					};
					UE_LOG(LogTemp, Display, TEXT("BLOCK %.2f | %s | %s"), Pair.Clock, *Tell(Who[0]), *Tell(Who[1]));
				}
			};
			double Began = 0; // the drive
			Pair.Run(1);
			Who[0]->Intent.bBlock = true;
			Who[0]->Intent.PadLevel = Mine;
			Who[1]->Intent.PadLevel = Theirs;
			if (bAlone)
			{
				Pair.Run(1);
				const TArray<double> Ways = What == TEXT("free") ? TArray<double>{90, -90, 0, 180} : TArray<double>{90, -90, 90};
				for (const double Way : Ways)
				{
					Who[0]->Intent.Move = Pair.Direction(Way);
					const FVector From = Who[0]->CentreOfMass();
					Pair.Run(What == TEXT("free") ? 1 : 1.8);
					UE_LOG(LogTemp, Display, TEXT("BLOCK went %.2f m towards %.0f"), FVector::DotProduct(Who[0]->CentreOfMass() - From, Pair.Direction(Way)) / 100, Way);
				}
				Who[0]->Intent.Move = FVector::ZeroVector;
				Pair.Run(1);
			}
			else
			{
				Who[1]->Intent.bBlock = What == TEXT("drive") || What == TEXT("push");
				Pair.Run(What == TEXT("stand") ? 1 : 0.6);
				Began = Pair.Clock;
				Who[0]->Intent.Move = Ahead;
				Who[1]->Intent.Move = What == TEXT("drive") ? -Ahead : FVector::ZeroVector;
				Pair.Run(3);
			}
			Sum += Along(Who[0]);
			for (int32 Side = 0; Side < 2; ++Side)
			{
				Fell[Side] = Fell[Side] < 0 ? -1 : FMath::Max(0.0, Fell[Side] - Began);
				Stood[Side] += Fell[Side] < 0 ? Pair.Clock - Began : Fell[Side];
			}
			MineUp += Fell[0] < 0;
			TheirsUp += Fell[1] < 0;
			UE_LOG(LogTemp, Display, TEXT("BLOCK start %d: blocker at %+.2f m, other at %+.2f m, fell at %.1f and %.1f s"), Start, Along(Who[0]), Along(Who[1]) - 1.05, Fell[0], Fell[1]);
			if (!File.IsEmpty())
			{
				FFileHelper::SaveStringArrayToFile(Lines[0], *(ToolFile(File) + TEXT("_a.csv")));
				FFileHelper::SaveStringArrayToFile(Lines[1], *(ToolFile(File) + TEXT("_b.csv")));
			}
		}
		UE_LOG(LogTemp, Display, TEXT("MEASURE %s %.0f fps, pads %.1f against %.1f: blocker moved %+.2f m on average, stayed up %d and %d of %d, for %.1f and %.1f s"), *What, Rate, Mine, Theirs, Sum / Starts, MineUp, TheirsUp, Starts, Stood[0] / Starts, Stood[1] / Starts);
		if (Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureBlockCommand(TEXT("lev.MeasureBlock"), TEXT("Two athletes in a block: how far one drives the other, and whether they stay up."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureBlock));
}

#endif
