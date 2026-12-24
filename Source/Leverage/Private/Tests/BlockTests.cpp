#include "BlockDrill.h"
#include "BlockReferee.h"
#include "PairField.h"
#include "SimUnits.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	const TCHAR* CallNames[] = {TEXT("live"), TEXT("got there"), TEXT("too late"), TEXT("put down"), TEXT("left the lane")};

	struct FTally
	{
		int32 Tries = 0;
		int32 Calls[5] = {};
		int32 BlockerFell = 0;

		FString Text() const
		{
			FString Line = FString::Printf(TEXT("%d tries, the blocker fell in %d:"), Tries, BlockerFell);
			for (int32 Call = 1; Call < 5; ++Call)
			{
				Line += FString::Printf(TEXT(" %d %s"), Calls[Call], CallNames[Call]);
			}
			return Line;
		}
	};

	/** The computer plays the blocking drill against itself. */
	bool PlayDrill(int32 Seed, float Rate, FTally& Tally)
	{
		FTestField Field;
		ABlockReferee* Referee = Field.World->SpawnActor<ABlockReferee>();
		Referee->StartMatch(Seed);
		ABlockReferee::EPhase Before = Referee->GetPhase();
		double Clock = 0, Touched = 0, Fell[2] = {-1, -1};
		for (int32 Frame = 0; Frame < Rate * 100 && Referee->GetPhase() != ABlockReferee::EPhase::Final; ++Frame)
		{
			Field.World->Tick(LEVELTICK_All, 1.f / Rate);
			++GFrameCounter;
			const ABlockReferee::EPhase Now = Referee->GetPhase();
			const AAthlete* Blocker = Referee->GetPlayer(Referee->GetBlockerSide());
			const AAthlete* Rusher = Referee->GetPlayer(1 - Referee->GetBlockerSide());
			if (Now == ABlockReferee::EPhase::Live)
			{
				Clock += 1.0 / Rate;
				Touched += Rusher->IsInTouch() ? 1.0 / Rate : 0;
				Fell[0] = Fell[0] < 0 && !Blocker->IsUp() ? Clock : Fell[0];
				Fell[1] = Fell[1] < 0 && !Rusher->IsUp() ? Clock : Fell[1];
			}
			if (Now == ABlockReferee::EPhase::Whistle && Before == ABlockReferee::EPhase::Live)
			{
				const FVector Where = Rusher->CentreOfMass() / 100;
				UE_LOG(LogTemp, Display, TEXT("TRY %d.%d %s after %.1f s at %.1f %.1f m: touching for %.1f s, blocker fell at %.1f s, rusher at %.1f s"), Seed, Referee->GetMatch().TriesPlayed() - 1,
					CallNames[static_cast<int32>(Referee->GetRush().GetCall())], Clock, Where.X, Where.Y, Touched, Fell[0], Fell[1]);
				++Tally.Tries;
				++Tally.Calls[static_cast<int32>(Referee->GetRush().GetCall())];
				Tally.BlockerFell += Fell[0] >= 0;
				Clock = Touched = 0;
				Fell[0] = Fell[1] = -1;
			}
			Before = Now;
		}
		return Referee->GetPhase() == ABlockReferee::EPhase::Final;
	}

	constexpr float Rates[] = {30.f, 60.f, 120.f};

	struct FPush
	{
		double MovedM = 0;       // the first one, the way he faces
		double StoodSeconds = 0; // after the push began, whoever fell first
		double MostHelp = 0;     // N and Nm together, of both, while both are up
		double HelpAfter = 0;    // and after one fell
		double Touched = 0;      // share of the time
	};

	/** Two equal athletes drive into each other from arm's length for two seconds. */
	FPush PushEachOther(float Rate, float Yaw, float Pads, float TheirPads)
	{
		FPairField Pair(1.05, Yaw, Rate);
		AAthlete* Who[2] = {Pair.Tackler, Pair.Runner};
		Pair.Run(1);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			Who[Side]->Intent.bBlock = true;
			Who[Side]->Intent.PadLevel = Side == 0 ? Pads : TheirPads;
		}
		Pair.Run(0.6);
		const FVector Ahead = Pair.Direction(0);
		const FVector From = Who[0]->CentreOfMass();
		Who[0]->Intent.Move = Ahead;
		Who[1]->Intent.Move = -Ahead;
		FPush Push;
		bool bBothUp = true;
		constexpr double Seconds = 2;
		Pair.Run(Seconds, [&]
		{
			bBothUp &= Who[0]->IsUp() && Who[1]->IsUp();
			Push.StoodSeconds += bBothUp ? 1 / Rate : 0;
			Push.Touched += Who[0]->IsInTouch() ? 1 / (Rate * Seconds) : 0;
			for (const AAthlete* One : Who)
			{
				// Once one of them lies there, the other runs on, and a runner is helped.
				double& Most = bBothUp ? Push.MostHelp : Push.HelpAfter;
				Most = FMath::Max(Most, One->HelpForceN().Size() + One->HelpTorqueNm().Size());
			}
		});
		Push.MovedM = FVector::DotProduct(Who[0]->CentreOfMass() - From, Ahead) * SimUnits::MPerCm;
		return Push;
	}

	FAutoConsoleCommand MeasureDrillCommand(TEXT("lev.MeasureDrill"), TEXT("lev.MeasureDrill <matches> <first seed> <frames per second> [quit]: the computer plays the blocking drill against itself."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() < 3)
		{
			return;
		}
		FTally Tally;
		for (int32 Match = 0; Match < FCString::Atoi(*Args[0]); ++Match)
		{
			PlayDrill(FCString::Atoi(*Args[1]) + Match, FCString::Atof(*Args[2]), Tally);
		}
		UE_LOG(LogTemp, Display, TEXT("MEASURE %s"), *Tally.Text());
		if (Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockLowManTest, "Leverage.Block.LowManWins", PhysicsTestFlags)
bool FBlockLowManTest::RunTest(const FString&)
{
	constexpr int32 Starts = 8;
	for (const float Rate : Rates)
	{
		double Low = 0, Stood = 0, Help = 0, After = 0, Touched = 0;
		int32 LowWon = 0;
		for (int32 Start = 0; Start < Starts; ++Start)
		{
			// The low one stands on the other side every second time, so that the side cannot be the reason.
			const bool bFirst = Start % 2 == 0;
			const FPush Push = PushEachOther(Rate, 40 + Start * 53.f, bFirst ? 1 : 0, bFirst ? 0 : 1);
			const double Gained = bFirst ? Push.MovedM : -Push.MovedM;
			Low += Gained / Starts;
			LowWon += Gained > 0;
			Stood += Push.StoodSeconds / Starts;
			Touched += Push.Touched / Starts;
			Help = FMath::Max(Help, Push.MostHelp);
			After = FMath::Max(After, Push.HelpAfter);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: the low man gained %.2f m on average in two seconds, and ground in %d of %d; both stood for %.1f s, touching for %.0f%% of it; help %.0f, and %.0f after one fell"), Rate, Low, LowWon, Starts, Stood, Touched * 100, Help, After));
		TestTrue(TEXT("The low man drives the tall one back"), Low > 0.1);
		TestTrue(TEXT("In most tries"), LowWon * 2 > Starts);
		TestTrue(TEXT("Both stay on their feet for a sensible time"), Stood > 1.4);
		TestTrue(TEXT("They really push each other"), Touched > 0.7);
		TestEqual(TEXT("Nothing helps either of them"), Help, 0.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockStanceTest, "Leverage.Block.ShufflesWithoutCrossingFeet", PhysicsTestFlags)
bool FBlockStanceTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		FPairField Pair(2.2, 130, Rate);
		AAthlete* Me = Pair.Tackler;
		Pair.Run(1);
		Me->Intent.bBlock = true;
		Me->Intent.PadLevel = 0.5f;
		double Narrowest = 100, Help = 0;
		auto Watch = [&]
		{
			const FVector Across = Me->GetPart(FootR)->GetComponentLocation() - Me->GetPart(FootL)->GetComponentLocation();
			Narrowest = FMath::Min(Narrowest, FVector::DotProduct(Across, Me->GetPart(Pelvis)->GetRightVector()) * SimUnits::MPerCm);
			Help = FMath::Max(Help, Me->HelpForceN().Size() + Me->HelpTorqueNm().Size());
		};
		Pair.Run(1);
		const FVector Right = Pair.Direction(90);
		const FVector From = Me->CentreOfMass();
		auto Along = [&] { return FVector::DotProduct(Me->CentreOfMass() - From, Right) * SimUnits::MPerCm; };
		Me->Intent.Move = Right;
		Pair.Run(1.2, Watch);
		const double Went = Along();
		// Told to go back he has to stop first.
		double Farthest = Went, TurnedAfter = 0, Clock = 0;
		Me->Intent.Move = -Right;
		Pair.Run(1.8, [&]
		{
			Watch();
			Clock += 1 / Rate;
			TurnedAfter = Along() > Farthest ? Clock : TurnedAfter;
			Farthest = FMath::Max(Farthest, Along());
		});
		const double Back = Farthest - Along();
		AddInfo(FString::Printf(TEXT("%.0f fps: %.2f m to the right in 1.2 s, turned back after %.2f s and %.2f m, then %.2f m to the left by 1.8 s; the feet never closer than %.2f m"), Rate, Went, TurnedAfter, Farthest - Went, Back, Narrowest));
		TestTrue(TEXT("Turns back within a second"), TurnedAfter < 1);
		TestTrue(TEXT("Slides to the left"), Back > 0.3);
		TestTrue(TEXT("Slides to the right"), Went > 0.3);
		TestTrue(TEXT("The feet never cross"), Narrowest > 0.05);
		TestFalse(TEXT("Falls"), Me->HasFallen());
		TestEqual(TEXT("Without any help"), Help, 0.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockNobodyTest, "Leverage.Block.RusherAloneGetsThere", PhysicsTestFlags)
bool FBlockNobodyTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		// The other one stands behind him, out of the way.
		FPairField Pair(-2, 40, Rate);
		AAthlete* Rusher = Pair.Tackler;
		Rusher->Intent.bBlock = true;
		Pair.Run(1.5);
		const FVector From = Rusher->CentreOfMass();
		const FVector Way = Pair.Direction(0);
		Rusher->Intent.Move = Way;
		BlockDrill::FRush Rush;
		Pair.Run(BlockDrill::SecondsToGetThere + 0.1, [&]
		{
			BlockDrill::FView View;
			const FVector Went = Rusher->CentreOfMass() - From;
			View.Rusher = FVector2D(FVector::DotProduct(Went, Way), FVector::DotProduct(Went, Pair.Direction(90))) * SimUnits::MPerCm;
			View.bDown = Rusher->IsDown();
			Rush.Watch(View, 1 / Rate);
		});
		AddInfo(FString::Printf(TEXT("%.0f fps: with nobody in front of him he had %.1f s left"), Rate, Rush.SecondsLeft()));
		TestTrue(TEXT("Gets to the spot in time"), Rush.GetCall() == BlockDrill::ECall::GotThere);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockDrillPlayTest, "Leverage.Block.DrillEndsBothWays", PhysicsTestFlags)
bool FBlockDrillPlayTest::RunTest(const FString&)
{
	FTally All;
	for (const float Rate : Rates)
	{
		FTally Tally;
		for (int32 Match = 0; Match < 2; ++Match)
		{
			TestTrue(TEXT("The match comes to an end"), PlayDrill(100 + Match, Rate, Tally));
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: %s"), Rate, *Tally.Text()));
		All.Tries += Tally.Tries;
		All.Calls[static_cast<int32>(BlockDrill::ECall::GotThere)] += Tally.Calls[static_cast<int32>(BlockDrill::ECall::GotThere)];
	}
	const double Rushed = double(All.Calls[static_cast<int32>(BlockDrill::ECall::GotThere)]) / All.Tries;
	AddInfo(FString::Printf(TEXT("The rusher got there in %.0f%% of %d tries"), Rushed * 100, All.Tries));
	TestTrue(TEXT("Neither side wins more than about 70%"), Rushed >= 0.28 && Rushed <= 0.72);
	return true;
}

#endif
