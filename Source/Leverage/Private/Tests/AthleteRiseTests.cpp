#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float Rates[] = {30.f, 60.f, 120.f};

	/** One athlete who is knocked over. */
	struct FDownField
	{
		FTestField Field;
		float Rate;
		FRotator Facing;
		AAthlete* Athlete;
		double HelpWhileDown = 0;

		FDownField(float InRate, float Yaw, double Way, double Wait) : Rate(InRate), Facing(0, Yaw, 0)
		{
			// Away from the origin, so that a mix-up between body and world directions shows.
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Facing);
			Run(1);
			Athlete->Shove(Direction(Way), 250);
			Run(Wait);
		}

		FVector Direction(double Degrees) const { return FRotator(0, Facing.Yaw + Degrees, 0).Vector(); }

		/** Seconds until it is so, or -1. */
		double Run(double Seconds, TFunctionRef<bool()> Until = [] { return false; })
		{
			for (int32 Frame = 1; Frame <= FMath::RoundToInt(Seconds * Rate); ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				if (!Athlete->IsUp())
				{
					HelpWhileDown = FMath::Max(HelpWhileDown, Athlete->HelpForceN().Size() + Athlete->HelpTorqueNm().Size());
				}
				if (Until())
				{
					return Frame / Rate;
				}
			}
			return -1;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseTest, "Leverage.Body.GetsUpAgain", PhysicsTestFlags)
bool FRiseTest::RunTest(const FString&)
{
	struct FWay { const TCHAR* Name; double Degrees; };
	const FWay Ways[] = {{TEXT("forwards"), 0}, {TEXT("backwards"), 180}, {TEXT("to the left"), -90}, {TEXT("to the right"), 90}};
	for (const float Rate : Rates)
	{
		// It does not always work: ask for more than half, and at 30 fps, where it falls back more often, for a few.
		constexpr int32 Starts = 6;
		int32 AllUp = 0;
		for (const FWay& Way : Ways)
		{
			FString Times;
			int32 Up = 0;
			for (int32 Start = 0; Start < Starts; ++Start)
			{
				FDownField Down(Rate, 130.f + Start * 60.f, Way.Degrees, Start % 2 ? 1 : 3);
				TestFalse(TEXT("Knocked over"), Down.Athlete->IsUp());
				Down.Athlete->Intent.Move = Down.Direction(Start * 50);
				const double After = Down.Run(8, [&] { return Down.Athlete->IsUp(); });
				TestEqual(TEXT("Help while he was down"), Down.HelpWhileDown, 0.0);
				if (After < 0)
				{
					continue;
				}
				const bool bFellAgain = Down.Run(1.5, [&] { return !Down.Athlete->IsUp(); }) > 0;
				const double Speed = FVector::DotProduct(Down.Athlete->CentreOfMassVelocity(), Down.Direction(Start * 50)) * SimUnits::MPerCm;
				Up += !bFellAgain && Speed > 2;
				Times += FString::Printf(TEXT(" %.1f"), After);
				TestTrue(TEXT("The referee does not forget that he was down"), Down.Athlete->IsDown());
			}
			AllUp += Up;
			AddInfo(FString::Printf(TEXT("%.0f fps, fell %s: up and running in %d of %d, seconds:%s"), Rate, Way.Name, Up, Starts, *Times));
			TestTrue(TEXT("There is a way up from every side"), Up > 0 || Rate < 60);
		}
		TestTrue(TEXT("Gets up within 8 s and runs on"), AllUp > (Rate < 60 ? Starts / 2 : 2 * Starts));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseNoKeyTest, "Leverage.Body.StaysDownUnasked", PhysicsTestFlags)
bool FRiseNoKeyTest::RunTest(const FString&)
{
	FDownField Down(60, 130, 0, 1);
	TestTrue(TEXT("Nobody gets up who does not want to go anywhere"), Down.Run(4, [&] { return Down.Athlete->IsUp(); }) < 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseHeldTest, "Leverage.Body.CannotGetUpWhileHeld", PhysicsTestFlags)
bool FRiseHeldTest::RunTest(const FString&)
{
	int32 Held = 0;
	for (const float Rate : Rates)
	{
		for (const float Way : {0.f, 180.f})
		{
			FPairField Pair(0.65, 40, Rate);
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			Pair.Run(1);
			TestEqual(TEXT("Both hands hold him"), Pair.Tackler->HandsHolding(), 2);
			Pair.Runner->Shove(Pair.Direction(Way), 300);
			Pair.Tackler->Shove(Pair.Direction(Way), 300);
			Pair.Run(1.5);
			TestFalse(TEXT("He goes down"), Pair.Runner->IsUp());
			Pair.Runner->Intent.Move = Pair.Direction(180);
			bool bUp = false;
			double Seconds = 0;
			Pair.Run(5, [&]
			{
				if (Pair.Tackler->HandsHolding() == 2)
				{
					Seconds += 1 / Rate;
					bUp |= Pair.Runner->IsUp();
				}
			});
			Held += Seconds > 2;
			AddInfo(FString::Printf(TEXT("%.0f fps, down %s: held with both hands for %.1f s, %s"), Rate, Way > 0 ? TEXT("backwards") : TEXT("forwards"), Seconds, bUp ? TEXT("GOT UP") : TEXT("stayed down")));
			TestFalse(TEXT("Nobody gets up from under two hands that hold him"), bUp);
		}
	}
	TestTrue(TEXT("Mostly the hold lasted"), Held >= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRiseWrapTest, "Leverage.Body.WrapsAgainAfterGettingUp", PhysicsTestFlags)
bool FRiseWrapTest::RunTest(const FString&)
{
	int32 Wrapped = 0;
	for (const float Rate : Rates)
	{
		for (const float Yaw : {40.f, 200.f})
		{
			FPairField Pair(5, Yaw, Rate);
			Pair.Run(1);
			Pair.Tackler->Shove(Pair.Direction(0), 250);
			Pair.Run(1);
			TestFalse(TEXT("The tackler lies on the ground"), Pair.Tackler->IsUp());
			bool bHeld = false;
			Pair.Run(9, [&]
			{
				const FVector To = Pair.Runner->CentreOfMass() - Pair.Tackler->CentreOfMass();
				Pair.Tackler->Intent.Move = To.GetSafeNormal2D();
				Pair.Tackler->Intent.bWrap = To.Size2D() < 200;
				bHeld |= Pair.Tackler->IsUp() && Pair.Tackler->IsWrapping();
			});
			Wrapped += bHeld;
		}
	}
	AddInfo(FString::Printf(TEXT("Took hold after getting up in %d of 6"), Wrapped));
	TestTrue(TEXT("Mostly gets up, goes there and takes hold"), Wrapped >= 4);
	return true;
}

#endif
