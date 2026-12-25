#include "PairField.h"
#include "Football.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float Rates[] = {30.f, 60.f, 120.f};

	/**
	 * Runs a drill facing several ways and asks for most of them to work. One start proves little: rounding alone, which can differ
	 * between processors, decides whether a close call ends on the ground. At 30 fps he does fall more often (see docs/PHYSICS.md).
	 */
	bool MostlyWorks(float Rate, TFunctionRef<bool(float Yaw)> Drill)
	{
		const int32 Starts = Rate < 60 ? 8 : 4;
		int32 Worked = 0;
		for (int32 Start = 0; Start < Starts; ++Start)
		{
			Worked += Drill(130.f + Start * 360.f / Starts);
		}
		return Worked >= (Rate < 60 ? 4 : 3);
	}

	/** One athlete with the field to himself. */
	struct FRunField
	{
		FTestField Field;
		float Rate;
		FRotator Facing;
		AAthlete* Athlete;
		double MostPushN = 0;
		double MostLiftN = 0;
		double MostTurnNm = 0;

		FRunField(float InRate, float Yaw, double Wait) : Rate(InRate), Facing(0, Yaw, 0)
		{
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Facing);
			Run(Wait);
		}

		FVector Direction(double Degrees) const { return FRotator(0, Facing.Yaw + Degrees, 0).Vector(); }
		/** Speed over the ground in a direction, m/s. */
		double Speed(double Degrees) const { return FVector::DotProduct(Athlete->CentreOfMassVelocity(), Direction(Degrees)) * SimUnits::MPerCm; }

		void Run(double Seconds)
		{
			for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * Rate); ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				MostPushN = FMath::Max(MostPushN, Athlete->HelpForceN().Size2D());
				MostLiftN = FMath::Max(MostLiftN, FMath::Abs(Athlete->HelpForceN().Z));
				MostTurnNm = FMath::Max(MostTurnNm, Athlete->HelpTorqueNm().Size());
			}
		}
	};

	bool Touching(const AAthlete& One, const AAthlete& Other)
	{
		for (int32 Mine = 0; Mine < Count; ++Mine)
		{
			const UPrimitiveComponent* Part = Other.GetPart(static_cast<ESegment>(Mine));
			for (int32 Theirs = 0; Theirs < Count; ++Theirs)
			{
				if (One.GetPart(static_cast<ESegment>(Theirs))->ComponentOverlapComponent(const_cast<UPrimitiveComponent*>(Part), Part->GetComponentLocation(), Part->GetComponentQuat(), FCollisionQueryParams()))
				{
					return true;
				}
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunStraightTest, "Leverage.Run.RunsCutsAndStops", PhysicsTestFlags)
bool FRunStraightTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		TestTrue(TEXT("Runs, cuts, stops and stays up"), MostlyWorks(Rate, [this, Rate](float Yaw)
		{
			FRunField Drill(Rate, Yaw, 1.3);
			TestTrue(TEXT("No help for a body that stands"), Drill.MostPushN + Drill.MostLiftN + Drill.MostTurnNm == 0);
			Drill.Athlete->Intent.Move = Drill.Direction(0);
			Drill.Run(3);
			const double Straight = Drill.Speed(0);
			const double Sideways = Drill.Speed(90);
			Drill.Athlete->Intent.Move = Drill.Direction(45);
			Drill.Run(1.5);
			const double Cut = Drill.Speed(45);
			Drill.Athlete->Intent.Move = FVector::ZeroVector;
			Drill.Run(3);
			const double Stopped = Drill.Athlete->CentreOfMassVelocity().Size2D() * SimUnits::MPerCm;
			const bool bUp = !Drill.Athlete->HasFallen();
			AddInfo(FString::Printf(TEXT("%.0f fps: runs at %.1f m/s, %.1f m/s sideways, %.1f m/s after a cut, then stops to %.2f m/s, %s. Help up to %.0f N along, %.0f N up, %.0f N·m"), Rate, Straight, Sideways, Cut, Stopped, bUp ? TEXT("up") : TEXT("FELL"), Drill.MostPushN, Drill.MostLiftN, Drill.MostTurnNm));
			TestTrue(TEXT("The help stays within its limits"), Drill.MostPushN < 401 && Drill.MostLiftN < 301 && Drill.MostTurnNm < 540);
			return bUp && Straight > 4 && FMath::Abs(Sideways) < 0.8 && Cut > 3.5 && Stopped < 0.4;
		}));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunFastTest, "Leverage.Run.ReachesFullSpeed", PhysicsTestFlags)
bool FRunFastTest::RunTest(const FString&)
{
	// Straight ahead with the ball, from standing. At 30 fps he steers his legs too coarsely for this speed.
	constexpr double TenYardsM = 9.144;
	for (const float Rate : {60.f, 120.f})
	{
		TestTrue(TEXT("Gets to full speed, keeps it and stays up"), MostlyWorks(Rate, [this, Rate](float Yaw)
		{
			FRunField Drill(Rate, Yaw, 1);
			AFootball* Ball = Drill.Field.World->SpawnActor<AFootball>(Drill.Athlete->GetActorLocation() + Drill.Athlete->GetActorRightVector() * 60, FRotator::ZeroRotator);
			TestTrue(TEXT("Has the ball"), Drill.Athlete->TakeBall(Ball));
			Drill.Run(0.3);
			const FVector From = Drill.Athlete->GetPart(Pelvis)->GetComponentLocation();
			Drill.Athlete->Intent.Move = Drill.Direction(0);
			double TenYards = 0, Kept = 0, Slowest = MAX_dbl;
			for (int32 Frame = 1; Frame <= 6 * Rate; ++Frame)
			{
				Drill.Run(1 / Rate);
				const double Gone = ((Drill.Athlete->GetPart(Pelvis)->GetComponentLocation() - From) | Drill.Direction(0)) * SimUnits::MPerCm;
				TenYards = TenYards == 0 && Gone > TenYardsM ? Frame / Rate : TenYards;
				if (Frame > 3 * Rate)
				{
					Kept += Drill.Speed(0) / (3 * Rate);
					Slowest = FMath::Min(Slowest, Drill.Speed(0));
				}
			}
			const bool bUp = !Drill.Athlete->HasFallen();
			AddInfo(FString::Printf(TEXT("%.0f fps: 9.1 m after %.2f s, then %.1f m/s for 3 s and never under %.1f, %s"), Rate, TenYards, Kept, Slowest, bUp ? TEXT("up") : TEXT("FELL")));
			TestTrue(TEXT("The help stays within its limits"), Drill.MostPushN < 401 && Drill.MostLiftN < 301 && Drill.MostTurnNm < 540);
			return bUp && TenYards > 0 && TenYards < 2.2 && Kept > 7.5 && Slowest > 6.5;
		}));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunAnswerTest, "Leverage.Run.AnswersQuickly", PhysicsTestFlags)
bool FRunAnswerTest::RunTest(const FString&)
{
	constexpr int32 Tries = 8;
	constexpr double Never = 3;
	for (const float Rate : Rates)
	{
		TArray<double> Start, Cut;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			FRunField Drill(Rate, 130.f + Try * 360.f / Tries, 1.3);
			auto SecondsUntil = [&](TFunctionRef<bool()> Done)
			{
				double Seconds = 0;
				while (Seconds < Never && !Done())
				{
					Drill.Run(1 / Rate);
					Seconds += 1 / Rate;
				}
				return Seconds;
			};
			Drill.Athlete->Intent.Move = Drill.Direction(0);
			Start.Add(SecondsUntil([&] { return Drill.Speed(0) > 4; }));
			// The key comes at another moment of the stride each time.
			Drill.Run(1.5 + Try * 0.045);
			const double Was = Drill.Speed(0);
			Drill.Athlete->Intent.Move = Drill.Direction(90);
			// Half of the way from running straight on to running just as fast to the side.
			Cut.Add(SecondsUntil([&] { return Was - Drill.Speed(0) + Drill.Speed(90) > Was; }));
		}
		Start.Sort();
		Cut.Sort();
		AddInfo(FString::Printf(TEXT("%.0f fps: 4 m/s after %.2f s (%.2f to %.2f), half of a 90 degree cut after %.2f s (%.2f to %.2f)"), Rate, Start[Tries / 2], Start[0], Start.Last(), Cut[Tries / 2], Cut[0], Cut.Last()));
		TestTrue(TEXT("Gets going quickly"), Start[Tries / 2] < 1);
		TestTrue(TEXT("Cuts quickly"), Cut[Tries / 2] < 1.1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunFirstStepsTest, "Leverage.Run.PushesHardFromTheFirstStep", PhysicsTestFlags)
bool FRunFirstStepsTest::RunTest(const FString&)
{
	// At 30 fps he takes more careful steps.
	constexpr int32 Tries = 8;
	constexpr double Never = 3;
	for (const float Rate : {60.f, 120.f})
	{
		TArray<double> First, Again;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			FRunField Drill(Rate, 130.f + Try * 360.f / Tries, 1.3);
			auto SecondsUntil = [&](TFunctionRef<bool()> Done)
			{
				double Seconds = 0;
				while (Seconds < Never && !Done())
				{
					Drill.Run(1 / Rate);
					Seconds += 1 / Rate;
				}
				return Seconds;
			};
			Drill.Athlete->Intent.Move = Drill.Direction(0);
			First.Add(SecondsUntil([&] { return Drill.Speed(0) > 4; }));
			Drill.Run(1.5);
			// A hard stop must not make the next start careful.
			Drill.Athlete->Intent.Move = FVector::ZeroVector;
			Drill.Run(2);
			Drill.Athlete->Intent.Move = Drill.Direction(0);
			Again.Add(SecondsUntil([&] { return Drill.Speed(0) > 4; }));
			TestTrue(TEXT("The help stays within its limits"), Drill.MostPushN < 401 && Drill.MostLiftN < 301 && Drill.MostTurnNm < 540);
		}
		First.Sort();
		Again.Sort();
		AddInfo(FString::Printf(TEXT("%.0f fps: 4 m/s after %.2f s (%.2f to %.2f), after a stop %.2f s (%.2f to %.2f)"), Rate,
			First[Tries / 2], First[0], First.Last(), Again[Tries / 2], Again[0], Again.Last()));
		TestTrue(TEXT("Gets going quickly"), First[Tries / 2] < 0.7);
		TestTrue(TEXT("also when he has just stopped"), Again[Tries / 2] < 0.9);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunQuickFeetTest, "Leverage.Run.QuickFeetCutSooner", PhysicsTestFlags)
bool FRunQuickFeetTest::RunTest(const FString&)
{
	// The switch lev.Push adds a push from nowhere. It has to be worth something, keep to its limit, do nothing while two athletes touch, and not cost him his feet when he turns right round.
	constexpr int32 Tries = 8;
	constexpr double Never = 3;
	constexpr double LimitN = 450;
	IConsoleVariable* Push = IConsoleManager::Get().FindConsoleVariable(TEXT("lev.Push"));
	const float Was = Push->GetFloat();
	ON_SCOPE_EXIT { Push->Set(Was, ECVF_SetByConsole); };
	double Half[2];
	for (const bool bOn : {false, true})
	{
		Push->Set(bOn ? 1.f : 0.f, ECVF_SetByConsole);
		TArray<double> Cut;
		int32 Up = 0;
		double Most = 0;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			FRunField Drill(60, 130.f + Try * 360.f / Tries, 1.3);
			Drill.Athlete->Intent.Move = Drill.Direction(0);
			Drill.Run(2.5 + Try * 0.045);
			const double Before = Drill.Speed(0);
			Drill.Athlete->Intent.Move = Drill.Direction(90);
			double At = Never;
			for (int32 Frame = 1; Frame <= Never * 60; ++Frame)
			{
				Drill.Run(1.0 / 60);
				Most = FMath::Max(Most, Drill.Athlete->PushForceN().Size());
				At = At == Never && Before - Drill.Speed(0) + Drill.Speed(90) > Before ? Frame / 60.0 : At;
			}
			Cut.Add(At);
			Up += !Drill.Athlete->HasFallen();
		}
		Cut.Sort();
		Half[bOn] = Cut[Tries / 2];
		AddInfo(FString::Printf(TEXT("Quick feet %s: half of a 90 degree cut after %.2f s (%.2f to %.2f), up in %d of %d, pushed with up to %.0f N"), bOn ? TEXT("on") : TEXT("off"), Half[bOn], Cut[0], Cut.Last(), Up, Tries, Most));
		TestTrue(TEXT("Stays up"), Up >= Tries - 1);
		TestTrue(TEXT("Pushes only when it is on, and within the limit"), bOn ? Most > 0 && Most < LimitN * 1.01 : Most == 0);
	}
	TestTrue(TEXT("Cuts clearly sooner with it"), Half[1] < Half[0] - 0.15);

	// Right round at full speed, with the ball. A push that does not wait for his feet put him down in about half of these. Without any he goes down in about one of 25.
	constexpr int32 Rounds = 24;
	int32 Down = 0;
	for (int32 Try = 0; Try < Rounds; ++Try)
	{
		FRunField Drill(60, 20.f + Try * 360.f / Rounds, 1);
		Drill.Athlete->TakeBall(Drill.Field.World->SpawnActor<AFootball>(Drill.Athlete->GetActorLocation() + Drill.Athlete->GetActorRightVector() * 60, FRotator::ZeroRotator));
		Drill.Run(0.3);
		Drill.Athlete->Intent.Move = Drill.Direction(0);
		Drill.Run(2 + Try * 0.045);
		Drill.Athlete->Intent.Move = Drill.Direction(180);
		Drill.Run(3.5);
		Down += Drill.Athlete->HasFallen();
	}
	AddInfo(FString::Printf(TEXT("Quick feet on, right round with the ball: fell in %d of %d"), Down, Rounds));
	TestTrue(TEXT("Keeps his feet when he turns right round"), Down <= 5);

	// Two who run into each other: both are pushed on the way, and neither while they touch.
	int32 Frames = 0;
	int32 Pushed = 0;
	double Before = 0;
	for (const double Aside : {-0.2, 0.0, 0.2})
	{
		FPairField Pair(8, 40, 60, 0, Aside);
		Pair.Run(1);
		Pair.Tackler->Intent.Move = Pair.Direction(0);
		Pair.Runner->Intent.Move = Pair.Direction(180);
		bool bTouched = false;
		Pair.Run(2, [&]
		{
			const double Now = FMath::Max(Pair.Tackler->PushForceN().Size(), Pair.Runner->PushForceN().Size());
			// What a body feels in one frame it knows in the next.
			Frames += bTouched;
			Pushed += bTouched && Now > 0;
			Before = bTouched ? Before : FMath::Max(Before, Now);
			bTouched = Touching(*Pair.Tackler, *Pair.Runner);
		});
	}
	AddInfo(FString::Printf(TEXT("%d frames in touch, pushed in %d of them, with up to %.0f N before that"), Frames, Pushed, Before));
	TestTrue(TEXT("They met"), Frames > 10);
	TestTrue(TEXT("and were pushed on the way"), Before > 0);
	TestEqual(TEXT("Frames with a push while touching"), Pushed, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunWeaveTest, "Leverage.Run.StaysUpWeaving", PhysicsTestFlags)
bool FRunWeaveTest::RunTest(const FString&)
{
	// A new direction every 0.3 to 1.2 s, now and then none, as a player might steer him. He still goes down in about one of ten of these.
	constexpr int32 Tries = 40;
	int32 Fell = 0;
	for (int32 Try = 0; Try < Tries; ++Try)
	{
		FRandomStream Random(901 + Try);
		FRunField Drill(60, Random.FRandRange(-180.f, 180.f), 1);
		for (double Clock = 0; Clock < 10 && !Drill.Athlete->HasFallen();)
		{
			Drill.Athlete->Intent.Move = Drill.Direction(Random.FRandRange(-90.f, 90.f)) * (Random.FRand() < 0.15f ? 0 : 1);
			const double Hold = Random.FRandRange(0.3f, 1.2f);
			Drill.Run(Hold);
			Clock += Hold;
		}
		Fell += Drill.Athlete->HasFallen();
	}
	AddInfo(FString::Printf(TEXT("Fell in %d of %d weaves of 10 s"), Fell, Tries));
	TestTrue(TEXT("Seldom falls when the direction keeps changing"), Fell <= 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunLowTest, "Leverage.Run.StaysUpWhenLow", PhysicsTestFlags)
bool FRunLowTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		TestTrue(TEXT("Gets lower, and runs, cuts and stays up both ways"), MostlyWorks(Rate, [this, Rate](float Yaw)
		{
			double Hips[2];
			bool bWorks = true;
			for (const bool bLow : {false, true})
			{
				FRunField Drill(Rate, Yaw, 1.3);
				Drill.Athlete->Intent.PadLevel = bLow ? 1.f : 0.f;
				Drill.Run(1);
				const double Standing = Drill.Athlete->GetPart(Pelvis)->GetComponentLocation().Z;
				Drill.Athlete->Intent.Move = Drill.Direction(0);
				Drill.Run(1.5);
				Hips[bLow] = 0;
				for (int32 Frame = 0; Frame < Rate; ++Frame)
				{
					Drill.Run(1 / Rate);
					Hips[bLow] += Drill.Athlete->GetPart(Pelvis)->GetComponentLocation().Z / Rate;
				}
				const double Straight = Drill.Speed(0);
				Drill.Athlete->Intent.Move = Drill.Direction(-60);
				Drill.Run(1.5);
				const double Cut = Drill.Speed(-60);
				Drill.Athlete->Intent.Move = FVector::ZeroVector;
				Drill.Run(2);
				const bool bUp = !Drill.Athlete->HasFallen();
				AddInfo(FString::Printf(TEXT("%.0f fps, %s: hips %.0f cm high standing and %.0f running, %.1f m/s, %.1f m/s after a cut, %s"), Rate, bLow ? TEXT("low") : TEXT("upright"), Standing, Hips[bLow], Straight, Cut, bUp ? TEXT("up") : TEXT("FELL")));
				bWorks &= bUp && Straight > 2 && Cut > 2;
			}
			return bWorks && Hips[1] < Hips[0] - 5;
		}));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunOverTest, "Leverage.Run.NoHelpOverAFallenPlayer", PhysicsTestFlags)
bool FRunOverTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		int32 Frames = 0;
		int32 Helped = 0;
		double Before = 0;
		for (const double Aside : {-0.2, 0.0, 0.2})
		{
			FPairField Pair(5, 40, Rate, 0, Aside);
			Pair.Run(1);
			Pair.Tackler->Shove(Pair.Direction(0), 250);
			Pair.Run(3);
			TestFalse(TEXT("One lies on the ground"), Pair.Tackler->IsUp());
			Pair.Runner->Intent.Move = Pair.Direction(180);
			bool bTouched = false;
			Pair.Run(2.5, [&]
			{
				const double Help = Pair.Runner->HelpForceN().Size() + Pair.Runner->HelpTorqueNm().Size();
				// What a body feels in one frame it knows in the next.
				Frames += bTouched;
				Helped += bTouched && Help > 0;
				Before = bTouched ? Before : FMath::Max(Before, Help);
				bTouched = Touching(*Pair.Tackler, *Pair.Runner);
			});
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: %d frames in touch with someone lying down, helped in %d of them"), Rate, Frames, Helped));
		TestTrue(TEXT("The runner trod on him"), Frames > Rate * 0.1);
		TestTrue(TEXT("and was helped before that"), Before > 0);
		TestEqual(TEXT("Frames with help while touching"), Helped, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTroddenTest, "Leverage.Run.TheRefereeSeesTheWholeFoot", PhysicsTestFlags)
bool FTroddenTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		// Along a line, the outer edge of a foot is what goes over it.
		FRunField Drill(Rate, 0, 1);
		Drill.Athlete->Intent.Move = Drill.Direction(0);
		int32 Down = 0;
		double Missed = 0;
		TArray<FVector2D> OnGrass;
		for (int32 Frame = 0; Frame < 3 * Rate; ++Frame)
		{
			Drill.Run(1 / Rate);
			// What a body feels in one frame it knows in the next.
			for (const FVector2D& Spot : OnGrass)
			{
				Missed = FMath::Max(Missed, FMath::Sqrt(Drill.Athlete->GetTrodden().ComputeSquaredDistanceToPoint(Spot)));
			}
			Down += OnGrass.Num();
			OnGrass.Reset();
			for (const ESegment Foot : {FootL, FootR})
			{
				const FVector Half = Segments()[Foot].Size * SimUnits::CmPerM * 0.5;
				for (const FVector& Corner : {FVector(1, 1, -1), FVector(1, -1, -1), FVector(-1, 1, -1), FVector(-1, -1, -1)})
				{
					const FVector Spot = Drill.Athlete->GetPart(Foot)->GetComponentTransform().TransformPositionNoScale(Corner * Half);
					if (Spot.Z < 0)
					{
						OnGrass.Add(FVector2D(Spot));
					}
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: %d corners of a foot on the grass, missed by at most %.1f cm"), Rate, Down, Missed));
		TestTrue(TEXT("Feet came down"), Down > 10);
		TestTrue(TEXT("All of the foot counts"), Missed < 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRunNoHelpTest, "Leverage.Run.NoHelpInAHit", PhysicsTestFlags)
bool FRunNoHelpTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		FPairField Pair(9, 40, Rate, 0, 0.2);
		Pair.HandBall();
		Pair.Run(1);
		Pair.Runner->Intent.Move = Pair.Direction(180);
		Pair.Tackler->Intent.Move = Pair.Direction(0);
		Pair.Tackler->Intent.bWrap = true;
		int32 Frames = 0;
		int32 Helped = 0;
		double Before = 0;
		bool bTouched = false;
		Pair.Run(4, [&]
		{
			double Help = 0;
			for (const AAthlete* One : {Pair.Runner, Pair.Tackler})
			{
				Help += One->HelpForceN().Size() + One->HelpTorqueNm().Size();
			}
			// What a body feels in one frame it knows in the next.
			if (bTouched)
			{
				++Frames;
				Helped += Help > 0;
			}
			else if (Frames == 0)
			{
				Before = FMath::Max(Before, Help);
			}
			bTouched = Pair.Tackler->IsWrapping() || Touching(*Pair.Tackler, *Pair.Runner);
		});
		AddInfo(FString::Printf(TEXT("%.0f fps: %d frames in touch, helped in %d of them"), Rate, Frames, Helped));
		TestTrue(TEXT("They ran into each other"), Frames > Rate * 0.2);
		TestTrue(TEXT("Both were helped on the way there"), Before > 0);
		TestEqual(TEXT("Frames with help while touching"), Helped, 0);
	}
	return true;
}

#endif
