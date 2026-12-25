#include "LowDrill.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowThroughHitTest, "Leverage.Run.LowDrivesOnThroughAHit", PhysicsTestFlags)
bool FLowThroughHitTest::RunTest(const FString&)
{
	// A tackler of his own size runs at him, and he gets low just before. He has to drive on with his legs for a few steps, held or not.
	// Before he could do that he was down to 0.4 to 0.6 m/s half a second later, and fell over the tackler after 1.2 to 1.8 m.
	FLowDrill::FResults All;
	for (const double SpeedMps : {3.0, 4.0})
	{
		FLowDrill::FResults Results;
		for (int32 Try = 0; Try < 24; ++Try)
		{
			const FLowDrill::FResult One = FLowDrill::Run(60, Try, true, SpeedMps, true);
			Results.Add(One);
			All.Add(One);
		}
		AddInfo(FString::Printf(TEXT("Low, tackler at %.0f m/s: %s"), SpeedMps, *Results.Text()));
	}
	TestEqual(TEXT("They met every time"), All.Total, 48);
	TestTrue(TEXT("He drives on after the hit"), All.Mean() > 1.5);
	TestTrue(TEXT("and still moves half a second later"), All.After / All.Total > 0.8);
	TestTrue(TEXT("and keeps the ball"), All.Lost <= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowHoldsGroundTest, "Leverage.Run.LowGivesLessGroundFromAStand", PhysicsTestFlags)
bool FLowHoldsGroundTest::RunTest(const FString&)
{
	// He stands when the tackler comes, and wants to go forward from then on.
	// Against 3 m/s he gives almost a metre less when low, against 4 m/s little. Fewer tries than these cannot tell that from chance.
	constexpr int32 Tries = 48;
	FLowDrill::FResults Tall, Low;
	for (int32 Try = 0; Try < Tries; ++Try)
	{
		Tall.Add(FLowDrill::Run(60, Try, false, 3, false));
		Low.Add(FLowDrill::Run(60, Try, false, 3, true));
	}
	AddInfo(FString::Printf(TEXT("Tall: %s"), *Tall.Text()));
	AddInfo(FString::Printf(TEXT("Low: %s"), *Low.Text()));
	TestTrue(TEXT("They met every time"), Tall.Total == Tries && Low.Total == Tries);
	TestTrue(TEXT("Low he loses less ground"), Low.Mean() > Tall.Mean() + 0.3);
	return true;
}

#endif
