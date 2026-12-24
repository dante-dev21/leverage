#include "Athlete.h"
#include "Football.h"
#include "OneOnOneReferee.h"
#include "TestField.h"
#include "ToolFile.h"
#include "Show/MatchShow.h"
#include "Show/Replay.h"
#include "Show/SoundCraft.h"
#include "Components/SphereComponent.h"
#include "HAL/IConsoleManager.h"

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

	/** Seconds from the whistle to the next carry. */
	float Pause(int32 Seed, bool bSkip)
	{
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
			if (bSkip && Show->IsReplaying())
			{
				Show->SkipReplay();
			}
		}
		return Frames / 60.f;
	}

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
	int32 Last = 0;
	bool bForwards = true;
	bool bHidden = true;
	while (Show->IsReplaying())
	{
		const FVector Copy = Show->GetReplay()->GetPart(0, BodyPlan::Head)->GetComponentLocation();
		int32 Nearest = 0;
		double Off = UE_BIG_NUMBER;
		for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
		{
			const double Here = FMath::PointDistToSegment(Copy, Path[Index], Path[Index + 1]);
			if (Here < Off)
			{
				Off = Here;
				Nearest = Index;
			}
		}
		Farthest = FMath::Max(Farthest, Off);
		bForwards &= Nearest >= Last - 6; // lying still, he sways over the same place
		Last = Nearest;
		bHidden &= Referee->GetPlayer(0)->IsHidden() && Referee->GetPlayer(1)->IsHidden() && Referee->GetBall()->IsHidden();
		++Pictures;
		Field.Step(1.f / 60);
	}
	AddInfo(FString::Printf(TEXT("%d pictures, at most %.3f cm from where the head really was"), Pictures, Farthest));
	TestTrue(TEXT("The copy goes where the man went"), Farthest < 0.01);
	TestTrue(TEXT("and in the same order"), bForwards);
	TestTrue(TEXT("The real ones are out of sight meanwhile"), bHidden);
	TestTrue(TEXT("It is slow motion of two seconds or so, not longer than planned"), Pictures > 60 * 2 && Pictures < 60 * 3.6);
	TestFalse(TEXT("The next ones can be seen"), Referee->GetPlayer(0)->IsHidden());
	return true;
}

#endif
