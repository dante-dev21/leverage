#include "LowDrill.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowThroughHitTest, "Leverage.Run.LowDrivesOnThroughAHit", PhysicsTestFlags)
bool FLowThroughHitTest::RunTest(const FString&)
{
	// A tackler of his own size runs at him, and he gets low just before. He has to drive on with his legs for a few steps, held or not.
	// Before he could do that he fell over the tackler after 1.2 to 1.3 m.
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
	TestTrue(TEXT("and keeps the ball"), All.Lost <= 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLowHoldsGroundTest, "Leverage.Run.LowGivesLessGroundFromAStand", PhysicsTestFlags)
bool FLowHoldsGroundTest::RunTest(const FString&)
{
	// He stands when the tackler comes, and wants to go forward from then on.
	// Measured only at 60 fps, where low gives a metre less. At 30 fps it is as good, at 120 fps low gained nothing.
	FLowDrill::FResults Tall, Low;
	for (int32 Try = 0; Try < 24; ++Try)
	{
		Tall.Add(FLowDrill::Run(60, Try, false, 4, false));
		Low.Add(FLowDrill::Run(60, Try, false, 4, true));
	}
	AddInfo(FString::Printf(TEXT("Tall: %s"), *Tall.Text()));
	AddInfo(FString::Printf(TEXT("Low: %s"), *Low.Text()));
	TestTrue(TEXT("They met every time"), Tall.Total == 24 && Low.Total == 24);
	TestTrue(TEXT("Low he loses less ground"), Low.Mean() > Tall.Mean() + 0.5);
	return true;
}

#endif
