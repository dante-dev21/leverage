#include "OneOnOneReferee.h"
#include "Athlete.h"
#include "SimUnits.h"
#include "TestField.h"
#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	/** Counts how often a foot comes down. */
	struct FTreads
	{
		bool bDown[2] = {true, true};
		int32 Steps = 0;

		void Watch(const AAthlete& Who)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const UPrimitiveComponent* Foot = Who.GetPart(Side ? FootR : FootL);
				const FVector Half = Segments()[FootL].Size * 0.5;
				const double Sole = Foot->GetComponentLocation().Z * SimUnits::MPerCm - FMath::Abs(Foot->GetForwardVector().Z) * Half.X - FMath::Abs(Foot->GetRightVector().Z) * Half.Y - FMath::Abs(Foot->GetUpVector().Z) * Half.Z;
				Steps += !bDown[Side] && Sole < 0.015;
				bDown[Side] = Sole < 0.015 || (bDown[Side] && Sole < 0.04);
			}
		}
	};

	/** What came of one tackle. Metres, seconds, newton seconds. */
	struct FTackle
	{
		double Closing = 0, HipsHigh = 0;
		double Together = 0;    // the way both went from the hit until the runner was down
		double ToGround = 0;
		double Bend = 0;        // of the runner's chest against his hips, degrees, in the first half second
		double TacklerFell = -1, RunnerFell = -1;
		double Held = 0, Hands = 0;
		double PushOn = 0;      // what the tackler's legs push him towards the runner with, in the first half second
		double Apart = 0;       // between their chests, on average until the runner was down
		double LastApart = 0;   // and at that moment
		int32 TacklerSteps = 0, RunnerSteps = 0;
	};

	double Middle(TArray<double> Of)
	{
		Of.Sort();
		return Of.Num() ? Of[Of.Num() / 2] : 0;
	}

	/** The computer plays itself, and this follows what happens between the hit and the ground. */
	void MeasureTackles(const TArray<FString>& Args)
	{
		const int32 Matches = Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 1;
		const int32 First = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
		const float Rate = Args.Num() > 2 && Args[2].IsNumeric() ? FMath::Max(5.f, FCString::Atof(*Args[2])) : 60;
		TArray<FTackle> All;
		int32 Carries = 0, Scores = 0;
		for (int32 Seed = First; Seed < First + Matches; ++Seed)
		{
			FTestField Field;
			AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
			Referee->StartMatch(Seed);
			AOneOnOneReferee::EPhase Before = Referee->GetPhase();
			FTackle Now;
			FTreads Treads[2];
			FVector2D Start;
			double Clock = 0, Since = -1, Loose = 0, Speed = 0;
			auto Reset = [&] { Now = FTackle(); Treads[0] = Treads[1] = FTreads(); Since = -1; Loose = 0; };
			for (int32 Frame = 0; Frame < Rate * 200 && Referee->GetPhase() != AOneOnOneReferee::EPhase::Final; ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				const AOneOnOneReferee::EPhase Phase = Referee->GetPhase();
				if (Phase == AOneOnOneReferee::EPhase::Live)
				{
					Clock = Before == Phase ? Clock + 1 / Rate : 0;
					const AAthlete& Runner = *Referee->GetPlayer(Referee->GetCarrierSide());
					const AAthlete& Tackler = *Referee->GetPlayer(1 - Referee->GetCarrierSide());
					const FVector2D Both = FVector2D(Runner.CentreOfMass() + Tackler.CentreOfMass()) * 0.5 * SimUnits::MPerCm;
					const bool bTouch = Tackler.IsInTouch() && Runner.IsInTouch();
					if (Since < 0 && bTouch)
					{
						Reset();
						Since = Clock;
						Start = Both;
						Now.Closing = Speed;
						Now.HipsHigh = Tackler.GetPart(Pelvis)->GetComponentLocation().Z * SimUnits::MPerCm;
					}
					const FVector2D Between = FVector2D(Runner.CentreOfMass() - Tackler.CentreOfMass()).GetSafeNormal();
					Speed = FVector2D(Tackler.CentreOfMassVelocity() - Runner.CentreOfMassVelocity()) | Between * SimUnits::MPerCm;
					if (Since >= 0)
					{
						// Someone who breaks free and runs on starts afresh.
						Loose = bTouch ? 0 : Loose + 1 / Rate;
						if (Loose > 0.3 && Runner.IsUp())
						{
							Reset();
						}
					}
					if (Since >= 0)
					{
						const double T = Clock - Since;
						Now.ToGround = T;
						Now.Together = (Both - Start).Size();
						Now.Hands = FMath::Max(Now.Hands, static_cast<double>(Tackler.HandsHolding()));
						Now.Held += Tackler.HandsHolding() > 0 ? 1 / Rate : 0;
						Now.LastApart = FVector::Dist(Runner.GetPart(Chest)->GetComponentLocation(), Tackler.GetPart(Chest)->GetComponentLocation()) * SimUnits::MPerCm;
						Now.Apart += Now.LastApart / Rate;
						if (T < 0.5)
						{
							Now.Bend = FMath::Max(Now.Bend, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Runner.GetPart(Chest)->GetUpVector() | Runner.GetPart(Pelvis)->GetUpVector(), -1.0, 1.0))));
						}
						if (T < 0.5)
						{
							Now.PushOn += (FVector2D(Tackler.LegPushN()) | Between) / Rate;
						}
						Now.TacklerFell = Now.TacklerFell < 0 && !Tackler.IsUp() ? T : Now.TacklerFell;
						Now.RunnerFell = Now.RunnerFell < 0 && !Runner.IsUp() ? T : Now.RunnerFell;
						Treads[0].Watch(Tackler);
						Treads[1].Watch(Runner);
					}
				}
				if (Before == AOneOnOneReferee::EPhase::Live && Phase == AOneOnOneReferee::EPhase::Whistle)
				{
					++Carries;
					const OneOnOne::ECall Call = Referee->GetCarry().GetCall();
					Scores += Call == OneOnOne::ECall::Touchdown;
					if (Since >= 0 && Call != OneOnOne::ECall::Touchdown && Now.RunnerFell >= 0)
					{
						Now.Apart /= FMath::Max(Now.ToGround, 0.01);
						Now.TacklerSteps = Treads[0].Steps;
						Now.RunnerSteps = Treads[1].Steps;
						All.Add(Now);
						UE_LOG(LogTemp, Display, TEXT("TACKLE %d.%d hit at %.2f s closing at %.1f m/s, tackler's hips at %.2f m: down after %.2f s and %.2f m together, runner bends %.0f deg, fell after %.2f s (tackler %.2f s), steps %d and %d, held %.2f s with %.0f hands, chests %.2f m apart and %.2f at the end, his legs push %.0f Ns into him"),
							Seed, Referee->GetMatch().Side(0).Carries + Referee->GetMatch().Side(1).Carries - 1, Since, Now.Closing, Now.HipsHigh, Now.ToGround, Now.Together, Now.Bend, Now.RunnerFell, Now.TacklerFell, Now.TacklerSteps, Now.RunnerSteps, Now.Held, Now.Hands, Now.Apart, Now.LastApart, Now.PushOn);
					}
					Reset();
				}
				Before = Phase;
			}
		}
		auto Mid = [&All](TFunctionRef<double(const FTackle&)> What) { TArray<double> Of; for (const FTackle& Each : All) { Of.Add(What(Each)); } return Middle(Of); };
		auto Share = [&All](TFunctionRef<bool(const FTackle&)> What) { int32 Yes = 0; for (const FTackle& Each : All) { Yes += What(Each); } return 100 * Yes / FMath::Max(1, All.Num()); };
		UE_LOG(LogTemp, Display, TEXT("MEASURE %d carries at %.0f fps, %d scores, %d tackles. In the middle one: closing at %.1f m/s, down after %.2f s and %.2f m together, runner bends %.0f deg, held for %.2f s, chests %.2f m apart and %.2f at the end, tackler takes %.0f steps and falls after %.2f s, his legs push %.0f Ns into the runner"),
			Carries, Rate, Scores, All.Num(), Mid([](const FTackle& T) { return T.Closing; }), Mid([](const FTackle& T) { return T.ToGround; }), Mid([](const FTackle& T) { return T.Together; }), Mid([](const FTackle& T) { return T.Bend; }),
			Mid([](const FTackle& T) { return T.Held; }), Mid([](const FTackle& T) { return T.Apart; }), Mid([](const FTackle& T) { return T.LastApart; }), Mid([](const FTackle& T) { return static_cast<double>(T.TacklerSteps); }), Mid([](const FTackle& T) { return T.TacklerFell < 0 ? 9 : T.TacklerFell; }), Mid([](const FTackle& T) { return T.PushOn; }));
		UE_LOG(LogTemp, Display, TEXT("MEASURE of the tackles: with a hold %d%%, with both hands %d%%, held for a quarter second %d%%, his legs push on into the runner %d%%, still within 0.8 m of him at the end %d%%"),
			Share([](const FTackle& T) { return T.Hands > 0; }), Share([](const FTackle& T) { return T.Hands > 1; }), Share([](const FTackle& T) { return T.Held > 0.25; }), Share([](const FTackle& T) { return T.PushOn > 30; }), Share([](const FTackle& T) { return T.LastApart < 0.8; }));
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureTacklesCommand(TEXT("lev.MeasureTackles"), TEXT("lev.MeasureTackles <matches> <first seed> [frames per second] [quit]: the computer plays itself, and logs what happens between the hit and the ground."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureTackles));
}

#endif
