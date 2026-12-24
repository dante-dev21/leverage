#include "Athlete.h"
#include "Football.h"
#include "OneOnOneReferee.h"
#include "PairField.h"
#include "SimUnits.h"
#include "ToolFile.h"
#include "Show/HitWatch.h"
#include "Show/MatchShow.h"
#include "Show/Replay.h"
#include "Show/SoundCraft.h"
#include "Components/SphereComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

using EPhase = AOneOnOneReferee::EPhase;

namespace
{
	struct FMade
	{
		const TCHAR* Name;
		SoundCraft::FSound Sound;
		int32 Rate;
		float LeastSeconds;
		float MostSeconds;
		float LeastHz; // where the middle of its power has to lie
		float MostHz;
		bool bLoops;
	};

	TArray<FMade> MakeSounds()
	{
		using namespace SoundCraft;
		TArray<FMade> All;
		for (int32 Seed = 0; Seed < 3; ++Seed)
		{
			All.Add({TEXT("soft pads"), Pads(Seed, 0.2f), Rate, 0.1f, 0.5f, 40, 900, false});
			All.Add({TEXT("hard pads"), Pads(Seed, 0.9f), Rate, 0.1f, 0.6f, 60, 1500, false});
			All.Add({TEXT("helmet"), Helmet(Seed), Rate, 0.1f, 0.4f, 200, 2500, false});
			All.Add({TEXT("fall"), Fall(Seed), Rate, 0.2f, 0.8f, 30, 600, false});
			All.Add({TEXT("step"), Step(Seed), Rate, 0.08f, 0.3f, 60, 1500, false});
			All.Add({TEXT("bounce"), Bounce(Seed), Rate, 0.08f, 0.3f, 120, 1200, false});
		}
		All.Add({TEXT("whistle"), Whistle(0.75f), Rate, 0.6f, 1.f, 2000, 3600, false});
		All.Add({TEXT("murmur"), Murmur(1, 9), CrowdRate, 7, 12, 200, 1200, true});
		All.Add({TEXT("cheer"), Cheer(1, 9), CrowdRate, 7, 12, 350, 2200, true});
		return All;
	}

	/** The pitch that divides the power of a sound in two halves. */
	float MiddleHz(const FMade& Made)
	{
		constexpr int32 Bands = 160;
		constexpr float TopHz = 9000;
		TArray<double> Power;
		const int32 Size = FMath::Min(Made.Sound.Num(), 24000);
		for (int32 Band = 0; Band < Bands; ++Band)
		{
			const double Turn = UE_DOUBLE_TWO_PI * TopHz * FMath::Square((Band + 0.5) / Bands) / Made.Rate;
			const double Twice = 2 * FMath::Cos(Turn);
			double A = 0;
			double B = 0;
			for (int32 Index = 0; Index < Size; ++Index)
			{
				const double Next = Made.Sound[Index] + Twice * A - B;
				B = A;
				A = Next;
			}
			Power.Add((A * A + B * B - Twice * A * B) * (Band + 0.5)); // the bands get wider with their number
		}
		double Half = 0;
		for (const double Part : Power)
		{
			Half += Part * 0.5;
		}
		int32 Middle = 0;
		for (double Sum = Power[0]; Sum < Half && Middle < Bands - 1; Sum += Power[++Middle]) {}
		return TopHz * FMath::Square((Middle + 0.5) / Bands);
	}

	/** Everything about the real bodies that somebody could disturb. */
	struct FBodies
	{
		TArray<FTransform> Places;
		TArray<FVector> Speeds;
		TArray<float> Masses;
		TArray<ECollisionEnabled::Type> Collisions;

		explicit FBodies(const AOneOnOneReferee* Referee)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				for (int32 Segment = 0; Segment < BodyPlan::Count; ++Segment)
				{
					Add(Referee->GetPlayer(Side)->GetPart(static_cast<BodyPlan::ESegment>(Segment)));
				}
			}
			Add(Referee->GetBall()->GetBody());
		}

		bool operator==(const FBodies& Other) const
		{
			return Places.Num() == Other.Places.Num() && FMemory::Memcmp(Places.GetData(), Other.Places.GetData(), Places.Num() * sizeof(FTransform)) == 0
				&& Speeds == Other.Speeds && Masses == Other.Masses && Collisions == Other.Collisions;
		}

	private:
		void Add(const UPrimitiveComponent* Part)
		{
			Places.Add(Part->BodyInstance.GetUnrealWorldTransform());
			Places.Add(Part->GetComponentTransform());
			Speeds.Add(Part->GetPhysicsLinearVelocity());
			Speeds.Add(Part->GetPhysicsAngularVelocityInRadians());
			Masses.Add(Part->GetMass());
			Collisions.Add(Part->GetCollisionEnabled());
		}
	};

	/** The part of a path that is closest to a place. */
	int32 Nearest(const TArray<FVector>& Path, const FVector& Place, double& Off)
	{
		int32 Best = 0;
		Off = UE_BIG_NUMBER;
		for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
		{
			const double Here = FMath::PointDistToSegment(Place, Path[Index], Path[Index + 1]);
			if (Here < Off)
			{
				Off = Here;
				Best = Index;
			}
		}
		return Best;
	}

	/** Two athletes run past each other while a replay watches. Blows and the whistle are only said to have happened, so that their time is known. */
	struct FReel
	{
		FPairField Pair{30, 0, 60, 0, 4};
		AReplay* Replay = Pair.Field.World->SpawnActor<AReplay>();
		TArray<FVector> Path; // of the runner's hips
		TArray<double> Seen;  // what the pictures showed, in seconds from the whistle

		FReel()
		{
			Pair.HandBall();
			Pair.Runner->Intent.Move = Pair.Direction(180);
			Pair.Tackler->Intent.Move = Pair.Direction(0);
			Pair.Run(1);
		}

		void Run(double Seconds)
		{
			const AAthlete* const Both[2] = {Pair.Runner, Pair.Tackler};
			Pair.Run(Seconds, [&]
			{
				Replay->Record(Both, Pair.Ball, 1.f / 60);
				Path.Add(Pair.Runner->GetPart(BodyPlan::Pelvis)->GetComponentLocation());
			});
		}

		void Hit(float Ns) { Replay->Mark(FVector(Ns, 0, 0), Ns); }

		/** Blows the whistle, looks on for as long as the show does, and plays the replay. */
		void WhistleAndWatch()
		{
			Replay->End(FVector::ZeroVector);
			const int32 Whistle = Path.Num() - 1;
			Run(0.7);
			AAthlete* const Both[2] = {Pair.Runner, Pair.Tackler};
			if (!Replay->Start(Both, Pair.Ball))
			{
				return;
			}
			do
			{
				double Off;
				Seen.Add((Nearest(Path, Replay->GetPart(0, BodyPlan::Pelvis)->GetComponentLocation(), Off) - Whistle) / 60.0);
				Replay->Advance(1.f / 60);
			}
			while (!Replay->IsOver());
			Replay->Stop();
		}

		/** How many times longer than in reality the moments around this one were on the screen. */
		double Slowed(double Time) const
		{
			constexpr double Around = 0.15;
			return Seen.FilterByPredicate([Time](double Moment) { return FMath::Abs(Moment - Time) < Around; }).Num() / (2 * Around * 60);
		}

		FString Text() const { return Seen.IsEmpty() ? TEXT("no replay") : FString::Printf(TEXT("%d pictures, from %.2f to %.2f s after the whistle"), Seen.Num(), Seen[0], Seen.Last()); }
	};

	void SwitchReplays(bool bOn)
	{
		IConsoleManager::Get().FindConsoleVariable(TEXT("lev.Replay"))->Set(bOn, ECVF_SetByConsole);
	}

	/** Seconds from the whistle to the next carry. */
	float Pause(int32 Seed, bool bSkip, float OffAfter = 0)
	{
		const bool bWanted = AMatchShow::WantsReplays();
		ON_SCOPE_EXIT { SwitchReplays(bWanted); };
		FTestField Field;
		AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
		AMatchShow* Show = Field.World->SpawnActor<AMatchShow>();
		Show->Watch(Referee, nullptr);
		Referee->StartMatch(Seed);
		int32 Frames = 0;
		for (int32 Frame = 0; Frame < 60 * 60 && !(Frames > 0 && Referee->GetPhase() == EPhase::Set); ++Frame)
		{
			Field.Step(1.f / 60);
			Frames += Referee->GetPhase() == EPhase::Whistle;
			if (OffAfter > 0 && Frames == FMath::RoundToInt(OffAfter * 60))
			{
				SwitchReplays(false);
			}
			if (bSkip && Show->IsReplaying())
			{
				Show->SkipReplay();
			}
		}
		return Frames / 60.f;
	}

	/** Listens while the computer plays itself: how hard hits, falls and steps are, and how often one blow is reported twice. */
	void MeasureShow(const TArray<FString>& Args)
	{
		constexpr double OneBlowSeconds = 0.1; // two reports closer together than this are one blow, which lasts about 0.07 s
		constexpr float SettleSeconds = 0.7f;  // after the whistle the show still listens, until the replay
		auto Number = [&Args](int32 Index, int32 Otherwise) { return Args.Num() > Index ? FCString::Atoi(*Args[Index]) : Otherwise; };
		const int32 Rate = Number(2, 60);
		const TCHAR* Names[3] = {TEXT("hits"), TEXT("falls"), TEXT("steps")};
		TArray<float> Hard[3];
		int32 Twice[3] = {};
		int32 Carries = 0;
		for (int32 Match = 0; Match < Number(0, 1); ++Match)
		{
			FTestField Field;
			AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
			Referee->StartMatch(Number(1, 1) + Match);
			const TStrongObjectPtr<UHitWatch> Watch(NewObject<UHitWatch>());
			const AAthlete* Carrier = nullptr;
			double Clock = 0;
			float Settled = 0;
			double Last[3][2];
			for (int32 Frame = 0; Frame < Rate * 200 && Referee->GetPhase() != EPhase::Final; ++Frame)
			{
				const int32 Side = Referee->GetCarrierSide();
				if (Referee->GetPlayer(Side) != Carrier)
				{
					Carrier = Referee->GetPlayer(Side);
					Watch->Watch(Referee->GetPlayer(Side), Referee->GetPlayer(1 - Side));
					Settled = 0;
					Last[0][0] = Last[0][1] = Last[1][0] = Last[1][1] = Last[2][0] = Last[2][1] = -1;
					++Carries;
				}
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				Clock += 1.0 / Rate;
				Settled += Referee->GetPhase() == EPhase::Whistle ? 1.f / Rate : 0;
				for (const FHit& Hit : Watch->Gather(1.f / Rate))
				{
					if (Settled > SettleSeconds)
					{
						continue;
					}
					const int32 Kind = static_cast<int32>(Hit.Kind);
					double& Before = Last[Kind][Hit.bByCarrier ? 0 : 1];
					Twice[Kind] += Before >= 0 && Clock - Before < OneBlowSeconds - 0.001;
					Before = Clock;
					Hard[Kind].Add(Hit.ImpulseNs);
				}
			}
		}
		for (int32 Kind = 0; Kind < 3; ++Kind)
		{
			TArray<float>& All = Hard[Kind];
			All.Sort();
			auto Share = [&All](double Part) { return All.Num() > 0 ? All[FMath::FloorToInt((All.Num() - 1) * Part)] : 0.f; };
			// Two feet may well come down at almost the same time.
			const FString Doubled = Kind == static_cast<int32>(FHit::EKind::Step) ? FString() : FString::Printf(TEXT(". %d came less than %.1f s after another"), Twice[Kind], OneBlowSeconds);
			UE_LOG(LogTemp, Display, TEXT("MEASURE %d carries at %d fps: %d %s, half of them over %.0f Ns, one in ten over %.0f, the hardest %.0f%s"),
				Carries, Rate, All.Num(), Names[Kind], Share(0.5), Share(0.9), Share(1), *Doubled);
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureShowCommand(TEXT("lev.MeasureShow"), TEXT("lev.MeasureShow <matches> <first seed> <fps> [quit]: how hard hits, falls and steps are while the computer plays itself, and how often one blow is heard twice."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureShow));

	FAutoConsoleCommand SaveCommand(TEXT("lev.SaveSounds"), TEXT("lev.SaveSounds <folder> [quit]: writes every sound of the game to a file of 32-bit numbers, to look at or listen to."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		const double Began = FPlatformTime::Seconds();
		const TArray<FMade> All = MakeSounds();
		UE_LOG(LogTemp, Display, TEXT("SOUNDS %d made in %.2f s"), All.Num(), FPlatformTime::Seconds() - Began);
		for (int32 Index = 0; Index < All.Num() && Args.Num() > 0; ++Index)
		{
			const FMade& Made = All[Index];
			const TArrayView64<const uint8> Bytes(reinterpret_cast<const uint8*>(Made.Sound.GetData()), Made.Sound.Num() * sizeof(float));
			FFileHelper::SaveArrayToFile(Bytes, *FString::Printf(TEXT("%s/%02d_%s_%d.f32"), *ToolFile(Args[0]), Index, *FString(Made.Name).Replace(TEXT(" "), TEXT("_")), Made.Rate));
		}
		if (Args.Num() > 1)
		{
			FPlatformMisc::RequestExit(true);
		}
	}));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSoundsAreCleanTest, "Leverage.Show.SoundsAreClean", PhysicsTestFlags)
bool FSoundsAreCleanTest::RunTest(const FString&)
{
	for (const FMade& Made : MakeSounds())
	{
		const float Seconds = static_cast<float>(Made.Sound.Num()) / Made.Rate;
		float Peak = 0;
		float Step = 0;
		double Sum = 0;
		double Power = 0;
		for (int32 Index = 0; Index < Made.Sound.Num(); ++Index)
		{
			Peak = FMath::Max(Peak, FMath::Abs(Made.Sound[Index]));
			Step = Index > 0 ? FMath::Max(Step, FMath::Abs(Made.Sound[Index] - Made.Sound[Index - 1])) : Step;
			Sum += Made.Sound[Index];
			Power += FMath::Square(Made.Sound[Index]);
		}
		const float Hz = MiddleHz(Made);
		AddInfo(FString::Printf(TEXT("%s: %.2f s, peak %.2f, power %.3f, around %.0f Hz"), Made.Name, Seconds, Peak, FMath::Sqrt(Power / Made.Sound.Num()), Hz));
		TestTrue(FString::Printf(TEXT("%s is neither cut off nor too quiet"), Made.Name), Peak > 0.5f && Peak < 0.95f);
		TestTrue(FString::Printf(TEXT("%s lasts as long as it should"), Made.Name), Seconds > Made.LeastSeconds && Seconds < Made.MostSeconds);
		TestTrue(FString::Printf(TEXT("%s has the right pitch"), Made.Name), Hz > Made.LeastHz && Hz < Made.MostHz);
		TestTrue(FString::Printf(TEXT("%s does not push the speaker one way"), Made.Name), FMath::Abs(Sum / Made.Sound.Num()) < 0.01);
		if (Made.bLoops)
		{
			TestTrue(FString::Printf(TEXT("%s has no seam"), Made.Name), FMath::Abs(Made.Sound[0] - Made.Sound.Last()) <= Step);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s starts and ends at nothing"), Made.Name), FMath::Abs(Made.Sound[0]) < 0.001f && FMath::Abs(Made.Sound.Last()) < 0.001f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShowTouchesNothingTest, "Leverage.Show.TouchesNothing", PhysicsTestFlags)
bool FShowTouchesNothingTest::RunTest(const FString&)
{
	FTestField Field;
	AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
	AMatchShow* Show = Field.World->SpawnActor<AMatchShow>();
	Show->Watch(Referee, nullptr);
	Show->SetActorTickEnabled(false); // it gets its turn below, between two looks at the bodies
	Referee->StartMatch(1);
	int32 Disturbed = 0;
	int32 Replaying = 0;
	int32 Frames = 0;
	for (; Frames < 60 * 60 && Referee->GetMatch().Side(1).Carries < 2; ++Frames)
	{
		Field.Step(1.f / 60);
		const FBodies Before(Referee);
		Show->Tick(1.f / 60);
		Disturbed += !(FBodies(Referee) == Before);
		Replaying += Show->IsReplaying();
	}
	AddInfo(FString::Printf(TEXT("%d frames, %d of them during a replay"), Frames, Replaying));
	TestTrue(TEXT("There was something to see"), Replaying > 60);
	TestEqual(TEXT("Frames in which the show changed anything about a real body"), Disturbed, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShortPauseTest, "Leverage.Show.TheGameGoesOnSoon", PhysicsTestFlags)
bool FShortPauseTest::RunTest(const FString&)
{
	const float Watched = Pause(1, false);
	const float Skipped = Pause(1, true);
	AddInfo(FString::Printf(TEXT("%.2f s from the whistle to the next carry with a replay, %.2f s when it is skipped"), Watched, Skipped));
	TestTrue(TEXT("A replay does not hold the game up for long"), Watched > 2.5f && Watched < 4.1f);
	TestTrue(TEXT("Skipping it is quicker than having none"), Skipped > 0 && Skipped < 1.f);
	const float None = Pause(1, false, 0.2f);
	AddInfo(FString::Printf(TEXT("%.2f s when replays are turned off just after the whistle"), None));
	TestTrue(TEXT("Turning them off just after the whistle leaves the usual pause"), None > 1.9f && None < 2.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayTest, "Leverage.Show.ReplayShowsWhatHappened", PhysicsTestFlags)
bool FReplayTest::RunTest(const FString&)
{
	FTestField Field;
	AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
	AMatchShow* Show = Field.World->SpawnActor<AMatchShow>();
	Show->Watch(Referee, nullptr);
	Referee->StartMatch(2);
	TArray<FVector> Path; // of the carrier's head
	const int32 Carrier = Referee->GetCarrierSide();
	auto Head = [&] { return Referee->GetPlayer(Carrier)->GetPart(BodyPlan::Head)->GetComponentLocation(); };
	for (int32 Frame = 0; Frame < 60 * 20 && !Show->IsReplaying(); ++Frame)
	{
		Field.Step(1.f / 60);
		Path.Add(Head());
	}
	if (!TestTrue(TEXT("A replay begins"), Show->IsReplaying()))
	{
		return false;
	}
	double Farthest = 0;
	int32 Pictures = 0;
	int32 First = 0;
	int32 Last = 0;
	bool bForwards = true;
	bool bHidden = true;
	while (Show->IsReplaying())
	{
		double Off;
		const int32 Here = Nearest(Path, Show->GetReplay()->GetPart(0, BodyPlan::Head)->GetComponentLocation(), Off);
		Farthest = FMath::Max(Farthest, Off);
		First = Pictures == 0 ? Here : First;
		bForwards &= Here >= Last - 6; // lying still, he sways over the same place
		Last = Here;
		bHidden &= Referee->GetPlayer(0)->IsHidden() && Referee->GetPlayer(1)->IsHidden() && Referee->GetBall()->IsHidden();
		++Pictures;
		Field.Step(1.f / 60);
	}
	AddInfo(FString::Printf(TEXT("%d pictures of %d frames, at most %.3f cm from where the head really was"), Pictures, Last - First, Farthest));
	TestTrue(TEXT("The copy goes where the man went"), Farthest < 0.01);
	TestTrue(TEXT("and in the same order"), bForwards);
	TestTrue(TEXT("The real ones are out of sight meanwhile"), bHidden);
	TestTrue(TEXT("It is slow motion"), Pictures > 1.4 * (Last - First));
	TestTrue(TEXT("of two seconds or so, not longer than planned"), Pictures > 60 * 2 && Pictures < 60 * 3.6);
	TestFalse(TEXT("The next ones can be seen"), Referee->GetPlayer(0)->IsHidden());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOneBlowTest, "Leverage.Show.OneBlowIsOneSound", PhysicsTestFlags)
bool FOneBlowTest::RunTest(const FString&)
{
	// Two athletes who stand apart, and pushes that are only said to have happened, so that their strength is known.
	FPairField Pair(5);
	UPrimitiveComponent* Mine = Pair.Runner->GetPart(BodyPlan::Chest);
	UPrimitiveComponent* Theirs = Pair.Tackler->GetPart(BodyPlan::Chest);
	auto Listen = [&](const TArray<float>& Pushes, float Rate)
	{
		const TStrongObjectPtr<UHitWatch> Watch(NewObject<UHitWatch>());
		Watch->Watch(Pair.Runner, Pair.Tackler);
		TArray<FHit> Heard;
		for (int32 Frame = 0; Frame < Pushes.Num() + Rate; ++Frame)
		{
			if (Pushes.IsValidIndex(Frame) && Pushes[Frame] > 0)
			{
				Mine->OnComponentHit.Broadcast(Mine, Pair.Tackler, Theirs, FVector(Pushes[Frame] * SimUnits::CmPerM, 0, 0), FHitResult());
			}
			Heard.Append(Watch->Gather(1 / Rate));
		}
		return Heard;
	};
	auto IsOne = [this](const FString& What, const TArray<FHit>& Heard, float Ns)
	{
		TestEqual(FString::Printf(TEXT("%s is heard this often"), *What), Heard.Num(), 1);
		TestTrue(FString::Printf(TEXT("%s is as hard as its hardest frame"), *What), Heard.Num() > 0 && FMath::IsNearlyEqual(Heard[0].ImpulseNs, Ns, 0.1f));
	};
	// A blow into pads lasts about 0.07 s. It begins anywhere in a frame.
	for (const float Rate : {30.f, 60.f, 120.f})
	{
		for (int32 Part = 0; Part < 8; ++Part)
		{
			constexpr float Blow = 0.067f;
			auto Given = [&](float Time) { return 100 * (1 - FMath::Cos(UE_PI * FMath::Clamp(Time / Blow, 0.f, 1.f))); };
			TArray<float> Pushes;
			for (int32 Frame = 0; Frame < Rate / 5; ++Frame)
			{
				const float From = (Frame - Part / 8.f) / Rate;
				Pushes.Add(Given(From + 1 / Rate) - Given(From));
			}
			IsOne(FString::Printf(TEXT("A blow at %.0f fps that begins %d eighths into a frame"), Rate, Part), Listen(Pushes, Rate), FMath::Max(Pushes));
		}
	}
	// Taken from matches, at 60 fps.
	IsOne(TEXT("A blow that comes in two parts"), Listen({19, 46, 14, 29, 12, 14, 47, 25, 13, 11}, 60), 46);
	IsOne(TEXT("An arm and then a shoulder"), Listen({19, 24, 11, 37, 221, 93, 33, 38, 21, 31, 6}, 60), 221);
	TArray<float> Lean;
	Lean.Init(60, 60);
	IsOne(TEXT("A push that goes on"), Listen(Lean, 60), 60);
	TArray<float> Two;
	Two.SetNumZeroed(30);
	Two[0] = Two[20] = 90;
	TestEqual(TEXT("Two blows a third of a second apart are heard this often"), Listen(Two, 60).Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayMomentTest, "Leverage.Show.ReplayFindsTheMoment", PhysicsTestFlags)
bool FReplayMomentTest::RunTest(const FString&)
{
	constexpr double Slow = 1.4; // times longer than in reality
	auto Check = [this](const TCHAR* What, const FReel& Reel, double Moment)
	{
		AddInfo(FString::Printf(TEXT("%s: %s, %.1f times slower at %.2f s"), What, *Reel.Text(), Reel.Slowed(Moment), Moment));
		if (TestTrue(FString::Printf(TEXT("%s: there is a replay to look at"), What), Reel.Seen.Num() > 60 * 2 && Reel.Seen.Num() < 60 * 3.4))
		{
			TestTrue(FString::Printf(TEXT("%s: it is slow at the right moment"), What), Reel.Slowed(Moment) > Slow);
			TestTrue(FString::Printf(TEXT("%s: it shows what led up to that"), What), Reel.Seen[0] < Moment - 0.35);
			TestTrue(FString::Printf(TEXT("%s: it runs on until he is down"), What), Reel.Seen.Last() > 0.15);
		}
	};
	{
		FReel Reel;
		Reel.Run(2);
		Reel.Hit(100);
		Reel.Run(0.5);
		Reel.WhistleAndWatch();
		Check(TEXT("a hit and he is down"), Reel, -0.5);
	}
	{
		FReel Reel;
		Reel.Run(2);
		Reel.Hit(100);
		Reel.Run(1.5);
		Reel.Hit(45);
		Reel.Run(0.4);
		Reel.WhistleAndWatch();
		Check(TEXT("a hard hit, an escape and a softer tackle"), Reel, -0.4);
		TestTrue(TEXT("The softer tackle is the marked one"), Reel.Replay->MarkedPlace().X == 45);
	}
	{
		FReel Reel;
		Reel.Run(2);
		Reel.Hit(100);
		Reel.Run(0.3);
		Reel.Hit(45);
		Reel.Run(0.3);
		Reel.WhistleAndWatch();
		Check(TEXT("a hard hit and a softer one right after it"), Reel, -0.6);
		TestTrue(TEXT("The hard hit stays the marked one"), Reel.Replay->MarkedPlace().X == 100);
	}
	{
		FReel Reel;
		Reel.Run(2);
		Reel.Hit(100);
		Reel.Run(1.5);
		Reel.WhistleAndWatch();
		Check(TEXT("a tackler who is dragged along"), Reel, -1.5);
	}
	{
		FReel Reel;
		Reel.Run(2);
		Reel.Hit(100);
		Reel.Run(5);
		Reel.WhistleAndWatch();
		Check(TEXT("a hit five seconds before the whistle"), Reel, 0);
	}
	{
		FReel Reel;
		Reel.Run(3);
		Reel.WhistleAndWatch();
		Check(TEXT("pulled down without a hit"), Reel, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReplayOfTackleTest, "Leverage.Show.ReplayIsAboutTheTackle", PhysicsTestFlags)
bool FReplayOfTackleTest::RunTest(const FString&)
{
	// Real tackles. After every whistle the tackler is thrown against the carrier once more, and the replay must not care.
	FTestField Field;
	AOneOnOneReferee* Referee = Field.World->SpawnActor<AOneOnOneReferee>();
	AMatchShow* Show = Field.World->SpawnActor<AMatchShow>();
	Show->Watch(Referee, nullptr);
	Referee->StartMatch(1);
	const TStrongObjectPtr<UHitWatch> Watch(NewObject<UHitWatch>()); // hears the same as the show
	const AAthlete* Carrier = nullptr;
	TArray<FVector> Path;   // of the carrier's head, until the replay begins
	TArray<FVector> Places; // where they hit each other before the whistle, and where the ball was when it blew
	float Hardest[2] = {};  // before and after the whistle
	int32 Whistle = 0;      // where in the path a tackle was called
	int32 Replays = 0;
	int32 Harder = 0;
	bool bWasPlaying = false;
	int32 Match = 1;
	FVector Shown = FVector::ZeroVector;
	for (int32 Frame = 0; Frame < 60 * 300 && Harder < 3; ++Frame)
	{
		if (Referee->GetPhase() == EPhase::Final)
		{
			if (Harder > 0 || Match == 2)
			{
				break;
			}
			// In one match it can happen that no shove after the whistle was harder than the tackle. Then there is nothing to tell apart yet.
			Referee->StartMatch(++Match);
			Carrier = nullptr;
			Whistle = 0;
			bWasPlaying = false;
		}
		const int32 Side = Referee->GetCarrierSide();
		if (Referee->GetPlayer(Side) != Carrier)
		{
			Carrier = Referee->GetPlayer(Side);
			Watch->Watch(Referee->GetPlayer(Side), Referee->GetPlayer(1 - Side));
			Path.Reset();
			Places.Reset();
			Hardest[0] = Hardest[1] = 0;
			Whistle = 0;
		}
		Field.Step(1.f / 60);
		const bool bPlaying = Show->IsReplaying();
		const bool bBegins = bPlaying && !bWasPlaying;
		if (Whistle > 0 && bWasPlaying && !bPlaying)
		{
			double Off;
			const int32 Last = Nearest(Path, Shown, Off);
			AddInfo(FString::Printf(TEXT("the last of the pictures is of %.2f s after the whistle, %.3f cm off"), (Last - Whistle) / 60.0, Off));
			TestTrue(TEXT("The last picture is of the time after the whistle"), Last >= Whistle && Off < 0.01);
		}
		bWasPlaying = bPlaying;
		if (Referee->GetPlayer(Side) != Carrier)
		{
			continue; // the next carry has begun
		}
		if (bPlaying)
		{
			Shown = Show->GetReplay()->GetPart(0, BodyPlan::Head)->GetComponentLocation();
		}
		if (!bPlaying || bBegins) // the frame in which it begins is still in the recording
		{
			Path.Add(Carrier->GetPart(BodyPlan::Head)->GetComponentLocation());
		}
		for (const FHit& Hit : Watch->Gather(1.f / 60))
		{
			if (Hit.Kind == FHit::EKind::Body && (!bPlaying || bBegins))
			{
				// A blow is reported a little after it was hardest.
				const bool bBefore = Whistle == 0 || (Path.Num() - 1 - Whistle) / 60.f < Hit.Ago - 0.001f;
				float& Most = Hardest[bBefore ? 0 : 1];
				Most = FMath::Max(Most, Hit.ImpulseNs);
				if (bBefore)
				{
					Places.Add(Hit.Where);
				}
			}
		}
		if (Whistle == 0 && Referee->GetCarry().GetCall() == OneOnOne::ECall::Tackled)
		{
			Whistle = Path.Num() - 1;
			Places.Add(Referee->GetBall()->GetActorLocation());
			AAthlete* Tackler = Referee->GetPlayer(1 - Side);
			Tackler->Shove((Carrier->CentreOfMass() - Tackler->CentreOfMass()).GetSafeNormal(), 700);
		}
		if (Whistle > 0 && bBegins)
		{
			++Replays;
			Harder += Hardest[1] > Hardest[0];
			AddInfo(FString::Printf(TEXT("hits up to %.0f Ns before the whistle and up to %.0f after it"), Hardest[0], Hardest[1]));
			TestTrue(TEXT("The marked moment was before the whistle, or the whistle itself"), Places.Contains(Show->GetReplay()->MarkedPlace()));
		}
	}
	TestTrue(TEXT("There were replays of tackles"), Replays > 0);
	TestTrue(TEXT("After some whistles they hit each other harder than before"), Harder > 0);
	return true;
}

#endif
