#include "OneOnOneReferee.h"
#include "Athlete.h"
#include "ChaseCamera.h"
#include "SimUnits.h"
#include "TestField.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const TCHAR* CallNames[] = {TEXT("live"), TEXT("touchdown"), TEXT("tackled"), TEXT("out of bounds"), TEXT("no progress"), TEXT("fumble")};

	struct FTally
	{
		int32 Carries = 0;
		int32 Calls[6] = {};
		double Yards = 0;
		double Seconds = 0;

		FString Text() const
		{
			FString Line = FString::Printf(TEXT("%d carries, %.1f yards and %.1f s each:"), Carries, Yards / FMath::Max(1, Carries), Seconds / FMath::Max(1, Carries));
			for (int32 Call = 1; Call < 6; ++Call)
			{
				Line += FString::Printf(TEXT(" %d %s"), Calls[Call], CallNames[Call]);
			}
			return Line;
		}
	};

	/** The computer plays itself. */
	bool PlayMatch(int32 Seed, FTally& Tally)
	{
		FTestField Field;
		AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
		Referee->StartMatch(Seed);
		AOneOnOneReferee::EPhase Before = Referee->GetPhase();
		double Clock = 0, Nearest = 100, FirstHold = -1, Held = 0, Slip[2] = {-1, -1};
		for (int32 Frame = 0; Frame < 60 * 200 && Referee->GetPhase() != AOneOnOneReferee::EPhase::Final; ++Frame)
		{
			Field.Step(1.f / 60);
			const AOneOnOneReferee::EPhase Now = Referee->GetPhase();
			Tally.Seconds += Now == AOneOnOneReferee::EPhase::Live ? 1.0 / 60 : 0;
			if (Now == AOneOnOneReferee::EPhase::Live)
			{
				const AAthlete* Carrier = Referee->GetPlayer(Referee->GetCarrierSide());
				const AAthlete* Defender = Referee->GetPlayer(1 - Referee->GetCarrierSide());
				Clock += 1.0 / 60;
				Nearest = FMath::Min(Nearest, FVector::Dist2D(Carrier->CentreOfMass(), Defender->CentreOfMass()) * SimUnits::MPerCm);
				FirstHold = FirstHold < 0 && Defender->IsWrapping() ? Clock : FirstHold;
				Held += Defender->IsWrapping() ? 1.0 / 60 : 0;
				Slip[0] = Slip[0] < 0 && !Carrier->IsUp() ? Clock : Slip[0];
				Slip[1] = Slip[1] < 0 && !Defender->IsUp() ? Clock : Slip[1];
			}
			if (Now == AOneOnOneReferee::EPhase::Whistle && Before == AOneOnOneReferee::EPhase::Live)
			{
				UE_LOG(LogTemp, Display, TEXT("CARRY %d.%d %s after %.1f yards and %.1f s: nearest %.2f m, first hold at %.1f s, held for %.1f s, carrier fell at %.1f s, defender at %.1f s"), Seed, Referee->GetMatch().Side(0).Carries + Referee->GetMatch().Side(1).Carries - 1,
					CallNames[static_cast<int32>(Referee->GetCarry().GetCall())], Referee->GetCarry().Yards(), Clock, Nearest, FirstHold, Held, Slip[0], Slip[1]);
				Clock = Held = 0;
				Nearest = 100;
				FirstHold = Slip[0] = Slip[1] = -1;
				++Tally.Carries;
				++Tally.Calls[static_cast<int32>(Referee->GetCarry().GetCall())];
				Tally.Yards += Referee->GetCarry().Yards();
			}
			Before = Now;
		}
		return Referee->GetPhase() == AOneOnOneReferee::EPhase::Final;
	}

	FAutoConsoleCommand MeasureCommand(TEXT("lev.MeasureGame"), TEXT("lev.MeasureGame <matches> <first seed> [quit]: the computer plays itself and logs how carries end."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		FTally Tally;
		const int32 Seed = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
		for (int32 Match = 0; Match < (Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1); ++Match)
		{
			PlayMatch(Seed + Match, Tally);
		}
		UE_LOG(LogTemp, Display, TEXT("MEASURE %s"), *Tally.Text());
		if (Args.Num() > 2 && Args[2] == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarryStartsWithTheRunnerTest, "Leverage.Game.CarryStartsWithTheRunner", PhysicsTestFlags)
bool FCarryStartsWithTheRunnerTest::RunTest(const FString&)
{
	using EPhase = AOneOnOneReferee::EPhase;
	auto SecondsUntilLive = [](int32 HumanSide, bool bPresses, bool bHeldUp)
	{
		FTestField Field;
		AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
		Referee->HumanSide = HumanSide;
		Referee->HumanIntent.Move = bPresses ? FVector(1, 0, 0) : FVector::ZeroVector;
		Referee->StartMatch(1);
		if (bHeldUp)
		{
			Referee->EndPhaseIn(UE_BIG_NUMBER); // as the first page does
		}
		int32 Frames = 0;
		while (Referee->GetPhase() == EPhase::Set && Frames < 180)
		{
			Field.Step(1.f / 60);
			++Frames;
		}
		return Frames / 60.0;
	};
	// The first side has the ball in the first carry.
	const double Runs = SecondsUntilLive(0, true, false);
	TestTrue(*FString::Printf(TEXT("Running starts the carry: %.2f s"), Runs), Runs > 0.4 && Runs < 0.6);
	const double Waits = SecondsUntilLive(0, false, false);
	TestTrue(*FString::Printf(TEXT("It starts by itself for someone who waits: %.2f s"), Waits), Waits > 1.4 && Waits < 1.6);
	const double Defends = SecondsUntilLive(1, true, false);
	TestTrue(*FString::Printf(TEXT("A defender cannot start it: %.2f s"), Defends), Defends > 1.4 && Defends < 1.6);
	TestTrue(TEXT("Nothing starts while the first page is up"), SecondsUntilLive(0, true, true) >= 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChaseCameraTest, "Leverage.Game.SteeringSurvivesTheSwing", PhysicsTestFlags)
bool FChaseCameraTest::RunTest(const FString&)
{
	// You defend, looking down the field at the runner, and he gets past you.
	FTestField Field;
	auto Stand = [&Field](double X) { return Field.World->SpawnActor<AAthlete>(FVector(X, 0, 102.5), FRotator::ZeroRotator); };
	const AAthlete* You = Stand(0);
	const AAthlete* Ahead = Stand(400);
	const AAthlete* Past = Stand(-400);
	const FVector Forward(1, 0, 0);
	const FVector Back(-1, 0, 0);
	for (const FVector& Key : {Forward, Back})
	{
		AChaseCamera* Camera = Field.World->SpawnActor<AChaseCamera>();
		Camera->Follow(You, Ahead, true);
		auto Goes = [&](const FVector& Stick) { return Camera->Steer(Stick).X; };
		TestTrue(TEXT("Forward is towards the opponent"), Goes(Forward) > 0.99);
		double Least = 1;
		Camera->Follow(You, Past, true);
		Field.Step(3, [&] { Least = FMath::Min(Least, -Goes(Key)); });
		if (Key == Back)
		{
			TestTrue(TEXT("Back, which is towards the man who got past, stays towards him"), Least > 0.99);
		}
		else
		{
			TestTrue(TEXT("Forward turns with the view until it is towards him"), Goes(Key) < -0.99);
		}
		TestTrue(TEXT("A key pressed after that goes by the new view"), Goes(FVector::ZeroVector) == 0 && Goes(Forward) < -0.99 && Goes(Back) > 0.99);
	}

	// He holds back to chase, and then adds a sideways key to stay with a man who drifts across.
	const FVector BackRight = FVector(-1, 1, 0).GetSafeNormal();
	for (const float Joins : {0.1f, 0.7f, 1.3f, 3.f})
	{
		AChaseCamera* Camera = Field.World->SpawnActor<AChaseCamera>();
		Camera->Follow(You, Ahead, true);
		Camera->Steer(Back);
		Camera->Follow(You, Past, true);
		Field.Step(Joins, [&] { Camera->Steer(Back); });
		FVector Worst(-1, -1, 0);
		Field.Step(3, [&]
		{
			const FVector Goes = Camera->Steer(BackRight);
			Worst = FVector(FMath::Max(Worst.X, Goes.X), FMath::Max(Worst.Y, Goes.Y), 0);
		});
		TestTrue(TEXT("Adding right goes on chasing, and to the right of the view that faces the chase"), Worst.X < -0.6 && Worst.Y < -0.6); // the two men sway a little, so not exactly half and half
		TestTrue(TEXT("Letting go of right goes straight at him again"), Camera->Steer(Back).X < -0.99);
		Camera->Follow(Ahead, You, false);
		TestTrue(TEXT("In the next carry back is back"), Camera->Steer(Back).X < -0.99 && Camera->Steer(BackRight).Y > 0.7);
	}

	// He presses back late in the swing, when that is mostly sideways, and adds a sideways key once the view has settled.
	for (const float Pressed : {0.3f, 0.6f, 0.75f, 0.85f, 0.95f})
	{
		for (const double Side : {-1.0, 1.0})
		{
			AChaseCamera* Camera = Field.World->SpawnActor<AChaseCamera>();
			Camera->Follow(You, Ahead, true);
			Camera->Follow(You, Past, true);
			Field.Step(Pressed);
			Field.Step(3, [&] { Camera->Steer(Back); });
			const FVector Goes = Camera->Steer(FVector(-1, Side, 0).GetSafeNormal());
			AddInfo(FString::Printf(TEXT("Back after %.2f s, then %s: goes %.2f towards him"), Pressed, Side < 0 ? TEXT("left") : TEXT("right"), -Goes.X));
			TestTrue(TEXT("A sideways key never sends him away from the man he chases"), Goes.X < 0);
		}
	}

	// A stick that is never let go means the same all the time.
	{
		AChaseCamera* Camera = Field.World->SpawnActor<AChaseCamera>();
		Camera->Follow(You, Ahead, true);
		Camera->Steer(Back);
		Camera->Follow(You, Past, true);
		Field.Step(3, [&] { Camera->Steer(Back); });
		auto Swept = [&](double Degrees) { return Camera->Steer(FRotator(0, 180 - Degrees, 0).Vector()); };
		TArray<FVector> Out;
		for (int32 Degrees = 0; Degrees <= 85; Degrees += 5)
		{
			Out.Add(Swept(Degrees));
		}
		double Worst = 0;
		for (int32 Degrees = 85; Degrees >= 20; Degrees -= 5) // straight back leaves the sideways part out
		{
			Worst = FMath::Max(Worst, (Swept(Degrees) - Out[Degrees / 5]).Size());
		}
		AddInfo(FString::Printf(TEXT("Stick from back to right and back again: differs by at most %.2f"), Worst));
		TestTrue(TEXT("Sweeping the stick out and back goes the same way"), Worst < 0.01);
		TestTrue(TEXT("and still towards him"), Swept(0).X < -0.99);
		// With keys, letting go is exact.
		Camera->Steer(BackRight);
		Camera->Steer(FVector(0, 1, 0));
		TestTrue(TEXT("A back key pressed again goes by the new view"), Camera->Steer(BackRight).X > 0.6);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOneOnOneContestTest, "Leverage.Game.OneOnOneIsAContest", PhysicsTestFlags)
bool FOneOnOneContestTest::RunTest(const FString&)
{
	FTally Tally;
	for (const int32 Seed : {1, 2, 3})
	{
		TestTrue(TEXT("The match finishes"), PlayMatch(Seed, Tally));
	}
	AddInfo(Tally.Text());
	const int32 Scores = Tally.Calls[static_cast<int32>(OneOnOne::ECall::Touchdown)];
	const int32 Tackles = Tally.Calls[static_cast<int32>(OneOnOne::ECall::Tackled)];
	TestEqual(TEXT("Every carry is played"), Tally.Carries, 3 * 2 * OneOnOne::CarriesEach);
	TestTrue(TEXT("The ball carrier can win"), Scores >= Tally.Carries / 5);
	TestTrue(TEXT("The defender can win"), Tackles >= Tally.Carries / 5);
	return true;
}

#endif
