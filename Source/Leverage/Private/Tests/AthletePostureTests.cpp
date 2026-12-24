#include "PairField.h"
#include "AthleteParts.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	constexpr float Rates[] = {30.f, 60.f, 120.f};

	double Facing(const AAthlete& One, ESegment Part) { return One.GetPart(Part)->GetForwardVector().HeadingAngle(); }

	/** One athlete running straight ahead with the field to himself. */
	struct FRunner
	{
		FTestField Field;
		float Rate;
		FRotator Way;
		AAthlete* Athlete;

		FRunner(float InRate, double Effort, double Seconds, float Yaw = 130) : Rate(InRate), Way(0, Yaw, 0)
		{
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Way);
			Run(1);
			Go(0, Effort);
			Run(Seconds);
		}

		void Go(double Degrees, double Effort = 1) { Athlete->Intent.Move = (Way + FRotator(0, Degrees, 0)).Vector() * Effort; }

		void Run(double Seconds, TFunctionRef<void()> Watch = [] {})
		{
			for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * Rate); ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				Watch();
			}
		}
	};

	/** How well two movements go together: 1 is in step, -1 is one against the other. */
	double Together(const TArray<double>& One, const TArray<double>& Other)
	{
		double MeanOne = 0, MeanOther = 0;
		for (int32 Index = 0; Index < One.Num(); ++Index)
		{
			MeanOne += One[Index] / One.Num();
			MeanOther += Other[Index] / One.Num();
		}
		double Both = 0, SquareOne = 0, SquareOther = 0;
		for (int32 Index = 0; Index < One.Num(); ++Index)
		{
			Both += (One[Index] - MeanOne) * (Other[Index] - MeanOther);
			SquareOne += FMath::Square(One[Index] - MeanOne);
			SquareOther += FMath::Square(Other[Index] - MeanOther);
		}
		return Both / FMath::Sqrt(FMath::Max(SquareOne * SquareOther, UE_SMALL_NUMBER));
	}

	double SideToSide(const TArray<double>& Values)
	{
		return FMath::Max(Values) - FMath::Min(Values);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeadFirstTest, "Leverage.Posture.HeadTurnsFirst", PhysicsTestFlags)
bool FHeadFirstTest::RunTest(const FString&)
{
	constexpr ESegment Order[3] = {Head, Chest, Pelvis};
	for (const float Rate : Rates)
	{
		double Mean[3] = {0, 0, 0};
		double Latest = 0;
		constexpr int32 Tries = 8;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			const double Turn = Try % 2 ? -70 : 70;
			const double Seconds = 2.2 + 0.07 * Try; // at another moment of the stride each time
			// The same run without the key shows what is only the sway of the stride.
			TArray<double> Without[3];
			{
				FRunner Straight(Rate, 1, Seconds);
				Straight.Run(1, [&] { for (int32 Part = 0; Part < 3; ++Part) { Without[Part].Add(Facing(*Straight.Athlete, Order[Part])); } });
			}
			FRunner Runner(Rate, 1, Seconds);
			Runner.Go(Turn);
			double At[3] = {1, 1, 1};
			int32 Frame = 0;
			Runner.Run(1, [&]
			{
				for (int32 Part = 0; Part < 3; ++Part)
				{
					const double Turned = FMath::RadiansToDegrees(FMath::FindDeltaAngleRadians(Without[Part][Frame], Facing(*Runner.Athlete, Order[Part]))) * FMath::Sign(Turn);
					At[Part] = At[Part] == 1 && Turned > 10 ? (Frame + 1) / Rate : At[Part];
				}
				++Frame;
			});
			for (int32 Part = 0; Part < 3; ++Part)
			{
				Mean[Part] += At[Part] / Tries;
			}
			Latest = FMath::Max(Latest, At[0]);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: ms after the key, the head has turned 10 deg after %.0f (at most %.0f), the shoulders after %.0f, the hips after %.0f"), Rate, Mean[0] * 1000, Latest * 1000, Mean[1] * 1000, Mean[2] * 1000));
		TestTrue(TEXT("The head answers at once"), Latest < 0.11);
		TestTrue(TEXT("Then the shoulders, then the hips"), Mean[0] < Mean[1] && Mean[1] < Mean[2]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwistTest, "Leverage.Posture.ShouldersAndArmsGoAgainstTheLegs", PhysicsTestFlags)
bool FTwistTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Twisted[2];
		double Swung[2];
		for (const bool bJog : {false, true})
		{
			// As in the running tests, a fall now and then is allowed, more of them at 30 fps. How he moves is judged while he runs.
			const int32 Starts = Rate < 60 ? 8 : 4;
			int32 Up = 0;
			double Speed = 0, Against = 0, Left = 0, Right = 0, Twist = 0, Swing = 0, Nods = 0;
			for (int32 Start = 0; Start < Starts; ++Start)
			{
				FRunner Runner(Rate, bJog ? 0.4 : 1, 2.5, 130.f + Start * 360.f / Starts);
				TArray<double> Legs, Shoulders, Arms[2], Nod;
				const AAthlete& Athlete = *Runner.Athlete;
				Runner.Run(2.5, [&]
				{
					Legs.Add(Athlete.BendDeg(ThighR) - Athlete.BendDeg(ThighL)); // more as the left one goes ahead
					Shoulders.Add(FMath::RadiansToDegrees(FMath::FindDeltaAngleRadians(Facing(Athlete, Pelvis), Facing(Athlete, Chest))));
					Arms[0].Add(-Athlete.BendDeg(UpperArmL));
					Arms[1].Add(-Athlete.BendDeg(UpperArmR));
					Nod.Add(FMath::RadiansToDegrees(FMath::Asin(Athlete.GetPart(Head)->GetForwardVector().Z)));
				});
				if (!Athlete.HasFallen()) // he may be up again
				{
					++Up;
					Speed += Athlete.CentreOfMassVelocity().Size2D() * SimUnits::MPerCm;
					Against += Together(Legs, Shoulders);
					Left += Together(Legs, Arms[0]);
					Right += Together(Legs, Arms[1]);
					Twist += SideToSide(Shoulders);
					Swing += SideToSide(Arms[1]);
					Nods += SideToSide(Nod);
				}
			}
			const double Share = 1.0 / FMath::Max(1, Up);
			Twisted[bJog] = Twist * Share;
			Swung[bJog] = Swing * Share;
			AddInfo(FString::Printf(TEXT("%.0f fps, %s at %.1f m/s: shoulders turn %.0f deg against the hips from side to side (%.2f with the legs), arms swing %.0f deg (left %.2f, right %.2f), head nods %.0f deg, up %d of %d"), Rate, bJog ? TEXT("jogs") : TEXT("runs"),
				Speed * Share, Twisted[bJog], Against * Share, Swung[bJog], Left * Share, Right * Share, Nods * Share, Up, Starts));
			TestTrue(TEXT("Mostly stays up"), Up >= (Rate < 60 ? 4 : 3));
			TestTrue(TEXT("The shoulders turn against the legs"), Against * Share < -0.6);
			TestTrue(TEXT("Each arm goes with the other leg"), Left * Share < -0.6 && Right * Share > 0.6);
			TestTrue(TEXT("The gaze stays level"), Nods * Share < 25);
		}
		TestTrue(TEXT("Clearly, but no more than a spine can"), Twisted[0] > 15 && Twisted[0] < 60);
		TestTrue(TEXT("Less when he jogs"), Twisted[1] < Twisted[0] && Swung[1] < Swung[0]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReadyTest, "Leverage.Posture.WaitsReadyAndWatches", PhysicsTestFlags)
bool FReadyTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Alone;
		{
			FTestField Field;
			AAthlete* Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), FRotator::ZeroRotator);
			Field.Step(3);
			Alone = Athlete->GetPart(Pelvis)->GetComponentLocation().Z;
		}
		for (const float ImpulseNs : {20.f, 60.f})
		{
			for (const double Way : {0.0, 90.0, 180.0, 270.0})
			{
				FPairField Pair(5, 40, Rate, 0, 1.5);
				Pair.Run(3);
				const AAthlete& Waiting = *Pair.Tackler;
				const FVector To = Pair.Runner->CentreOfMass() - Waiting.CentreOfMass();
				const double Off = FMath::RadiansToDegrees(FMath::FindDeltaAngleRadians(To.HeadingAngle(), Facing(Waiting, Head)));
				const double Hips = Waiting.GetPart(Pelvis)->GetComponentLocation().Z;
				double InFront = MAX_dbl;
				for (const ESegment Hand : Hands)
				{
					InFront = FMath::Min(InFront, FVector::DotProduct(Waiting.GetPart(Hand)->GetComponentLocation() - Waiting.GetPart(Chest)->GetComponentLocation(), Pair.Direction(0)));
				}
				TestEqual(TEXT("Waits without a step"), Waiting.StepsTaken(), 0);
				Pair.Tackler->Shove(Pair.Direction(Way), ImpulseNs);
				Pair.Run(3);
				AddInfo(FString::Printf(TEXT("%.0f fps: hips %.0f cm high (%.0f alone), hands %.0f cm in front, looks %.0f deg past him. %.0f Ns at %.0f deg: %s after %d steps"), Rate, Hips, Alone, InFront, Off, ImpulseNs, Way, Waiting.IsUp() ? TEXT("up") : TEXT("FELL"), Waiting.StepsTaken()));
				TestTrue(TEXT("Knees bent, hands in front, eyes on the other one"), Hips < Alone - 2 && InFront > 15 && FMath::Abs(Off) < 8);
				TestTrue(TEXT("Can take a shove like that"), Waiting.IsUp() && (ImpulseNs > 20 || Waiting.StepsTaken() == 0));
			}
		}
	}
	return true;
}

#endif
