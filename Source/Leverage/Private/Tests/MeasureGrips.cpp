#include "OneOnOneReferee.h"
#include "Athlete.h"
#include "TestField.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Lets the computer play itself and follows every hand that takes hold: for how long, how often it slips, and over which parts of the body it slides. */
	void MeasureGrips(const TArray<FString>& Args)
	{
		const int32 Matches = Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 1;
		const int32 First = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
		TArray<double> Lasted;
		int32 Slipped = 0, Moved = 0, Moves = 0;
		TMap<FString, int32> Ways;
		for (int32 Seed = First; Seed < First + Matches; ++Seed)
		{
			FTestField Field;
			AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
			Referee->StartMatch(Seed);
			double Since[2] = {0, 0};
			int32 Part[2] = {INDEX_NONE, INDEX_NONE};
			bool bMoved[2] = {false, false}, bSlipped[2] = {false, false};
			for (int32 Frame = 0; Frame < 60 * 200 && Referee->GetPhase() != AOneOnOneReferee::EPhase::Final; ++Frame)
			{
				Field.Step(1.f / 60);
				const AAthlete* Defender = Referee->GetPlayer(1 - Referee->GetCarrierSide());
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const int32 Now = Defender->HeldPart(Side);
					if (Part[Side] == INDEX_NONE && Now != INDEX_NONE)
					{
						Since[Side] = Frame;
						bMoved[Side] = bSlipped[Side] = false;
					}
					else if (Part[Side] != INDEX_NONE && Now == INDEX_NONE)
					{
						Lasted.Add((Frame - Since[Side]) / 60);
						Moved += bMoved[Side];
						Slipped += bSlipped[Side];
					}
					else if (Part[Side] != Now)
					{
						++Moves;
						bMoved[Side] = true;
						++Ways.FindOrAdd(FString::Printf(TEXT("%s to %s"), BodyPlan::Segments()[Part[Side]].Name, BodyPlan::Segments()[Now].Name));
					}
					Part[Side] = Now;
					bSlipped[Side] |= Defender->IsSlipping(Side);
				}
			}
		}
		Lasted.Sort();
		auto At = [&Lasted](double Share) { return Lasted.Num() ? Lasted[FMath::Min(Lasted.Num() - 1, FMath::FloorToInt(Lasted.Num() * Share))] : 0.0; };
		UE_LOG(LogTemp, Display, TEXT("MEASURE %d matches from seed %d: %d holds, a quarter let go within %.2f s, half within %.2f s, three quarters within %.2f s. %d of them slipped, %d of them on to another part, %d times in all"), Matches, First, Lasted.Num(), At(0.25), At(0.5), At(0.75), Slipped, Moved, Moves);
		Ways.ValueSort(TGreater<int32>());
		for (const TPair<FString, int32>& Way : Ways)
		{
			UE_LOG(LogTemp, Display, TEXT("MEASURE   %s: %d"), *Way.Key, Way.Value);
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureGripsCommand(TEXT("lev.MeasureGrips"), TEXT("lev.MeasureGrips <matches> <first seed> [quit]: the computer plays itself, and logs how long hands hold on and where they slide."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureGrips));
}

#endif
