// What happens between the hit and the ground when a tackler means to wrap someone up.
#include "ChaseDrill.h"
#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	struct FMeeting
	{
		int32 Hands = 0;      // the most that held him at once
		double Held = 0;      // seconds with at least one hand
		double PushNs = 0;    // what the tackler's legs pushed towards him with, in the first half second after the hit
		double Apart = 0;     // between their chests, on average in the 0.8 s after the hit, m
		double Bend = 0;      // the most that the runner's back bent and turned between hips and chest in the first half second, degrees
	};

	/** The two run at each other, a little to one side. */
	FMeeting Meet(float Rate, double AsideM, float Yaw)
	{
		FPairField Pair(5, Yaw, Rate, 0, AsideM);
		Pair.HandBall();
		Pair.Run(0.5);
		Pair.Runner->Intent.Move = Pair.Direction(180);
		Pair.Tackler->Intent.Move = Pair.Direction(0);
		Pair.Tackler->Intent.bWrap = true;
		Pair.Tackler->Intent.PadLevel = 0.6f;
		FMeeting Came;
		double Hit = -1;
		Pair.Run(3, [&]
		{
			if (Hit < 0 && Pair.Tackler->IsInTouch())
			{
				Hit = Pair.Clock;
			}
			// He goes for the man, as whoever steers him would.
			const FVector2D To = FVector2D(Pair.Runner->CentreOfMass() - Pair.Tackler->CentreOfMass()).GetSafeNormal();
			Pair.Tackler->Intent.Move = FVector(To, 0);
			const double T = Pair.Clock - Hit;
			if (Hit < 0 || T > 0.8)
			{
				return;
			}
			Came.Hands = FMath::Max(Came.Hands, Pair.Tackler->HandsHolding());
			Came.Held += Pair.Tackler->HandsHolding() > 0 ? 1 / Rate : 0;
			if (T < 0.5)
			{
				Came.Bend = FMath::Max(Came.Bend, FMath::RadiansToDegrees(Pair.Runner->GetPart(Pelvis)->GetComponentQuat().AngularDistance(Pair.Runner->GetPart(Chest)->GetComponentQuat())));
			}
			Came.PushNs += T < 0.5 ? (FVector2D(Pair.Tackler->LegPushN()) | To) / Rate : 0;
			Came.Apart += FVector::Dist(Pair.Runner->GetPart(Chest)->GetComponentLocation(), Pair.Tackler->GetPart(Chest)->GetComponentLocation()) * SimUnits::MPerCm / Rate / 0.8;
		});
		return Came;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTackleTogetherTest, "Leverage.Arms.TacklerAndRunnerGoOnTogether", PhysicsTestFlags)
bool FTackleTogetherTest::RunTest(const FString&)
{
	double Bend = 0; // over all frame rates
	for (const float Rate : {30.f, 60.f, 120.f})
	{
		constexpr double Asides[] = {-0.7, -0.45, -0.2, 0.2, 0.45, 0.7};
		constexpr float Yaws[] = {10.f, 100.f};
		constexpr int32 Tries = UE_ARRAY_COUNT(Asides) * UE_ARRAY_COUNT(Yaws);
		int32 Both = 0, Kept = 0;
		FMeeting Mean;
		for (const double Aside : Asides)
		{
			for (const float Yaw : Yaws)
			{
				const FMeeting Came = Meet(Rate, Aside, Yaw);
				Both += Came.Hands > 1;
				Kept += Came.Held > 0.4;
				Mean.Held += Came.Held / Tries;
				Mean.Apart += Came.Apart / Tries;
				Mean.PushNs += Came.PushNs / Tries;
				Mean.Bend += Came.Bend / Tries;
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, running at each other 20 to 70 cm aside: both hands took hold in %d of %d tries, he held on for over 0.4 s in %d, for %.2f s on average. The chests stayed %.2f m apart, the tackler's legs pushed on with %.0f Ns, the runner's back bent %.0f degrees"),
			Rate, Both, Tries, Kept, Mean.Held, Mean.Apart, Mean.PushNs, Mean.Bend));
		Bend += Mean.Bend / 3;
		// These four held before the back gave way to a hit as well. They are here so that it stays that way.
		TestTrue(TEXT("Both arms go around him, also when he runs past beside the tackler"), Both >= 8);
		TestTrue(TEXT("and hold on"), Kept >= 9);
		TestTrue(TEXT("The two stay together after the hit"), Mean.Apart < 0.8);
		TestTrue(TEXT("The tackler's legs push on"), Mean.PushNs > 15);
	}
	TestTrue(TEXT("The runner bends around the hit instead of standing like a post"), Bend > 21); // 17 with a back that stays firm, 25 with one that gives
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacklePassingTest, "Leverage.Arms.ShouldersTurnToSomeoneHeRunsPast", PhysicsTestFlags)
bool FTacklePassingTest::RunTest(const FString&)
{
	for (const float Rate : {30.f, 60.f, 120.f})
	{
		// He runs straight on, an arm's length beside a man who stands still.
		int32 Tries = 0, Got = 0;
		double Turn = 0;
		for (const double Aside : {-0.8, -0.65, 0.65, 0.8})
		{
			for (const float Effort : {0.3f, 0.5f, 0.7f})
			{
				FPairField Pair(3, 40, Rate, 0, Aside);
				Pair.Run(0.5);
				Pair.Tackler->Intent.Move = Pair.Direction(0) * Effort;
				Pair.Tackler->Intent.bWrap = true;
				double Held = 0, Most = -180;
				Pair.Run(3, [&]
				{
					Held += Pair.Tackler->HandsHolding() > 0 ? 1 / Rate : 0;
					const double Hips = Pair.Tackler->GetPart(Pelvis)->GetForwardVector().Rotation().Yaw, Shoulders = Pair.Tackler->GetPart(Chest)->GetForwardVector().Rotation().Yaw;
					Most = !Pair.Tackler->IsInTouch() && Pair.Tackler->IsUp() ? FMath::Max(Most, FMath::FindDeltaAngleDegrees(Hips, Shoulders) * FMath::Sign(Aside)) : Most;
				});
				++Tries;
				Got += Held > 0.2;
				Turn += Most;
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: running past a standing man 65 to 80 cm beside him, before they touch his shoulders turn %.0f degrees towards him, and he held him for over 0.2 s in %d of %d tries"), Rate, Turn / Tries, Got, Tries));
		TestTrue(TEXT("His shoulders turn to the man beside him"), Turn / Tries > 20); // 10 without
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTackleStrideTest, "Leverage.Arms.ShouldersStayWithTheStrideInAChase", PhysicsTestFlags)
bool FTackleStrideTest::RunTest(const FString&)
{
	for (const float Rate : {30.f, 60.f, 120.f})
	{
		// The computer's defender comes from the side at a runner who does not wait for him. Turning to him early would cost him the speed he needs.
		int32 Tries = 0, Down = 0;
		double Twist = 0;
		for (const double Side : {-2.5, 2.5})
		{
			for (const double Ahead : {3.5, 2.5})
			{
				for (const int32 Seed : {1, 7, 13, 19})
				{
					const FChaseDrill::FResult One = FChaseDrill::Run(Rate, Ahead, Side, Seed, false);
					++Tries;
					Down += One.bDown;
					Twist += One.Twist;
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: going after a runner from the side, his shoulders turn up to %.0f degrees against his hips before they touch, and he brings him down in %d of %d"), Rate, Twist / Tries, Down, Tries));
		TestTrue(TEXT("His shoulders stay with his stride"), Twist / Tries < 16); // 22 to 24 when he turned to everyone he reached for
	}
	return true;
}

#endif
