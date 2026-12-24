#include "Misc/AutomationTest.h"
#include "BlockDrill.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BlockDrill;

namespace
{
	FRush Rush(double X, double Y, bool bDown = false)
	{
		FRush One;
		One.Watch({FVector2D(X, Y), FBox2D(ForceInit), bDown}, 0.1);
		return One;
	}

	FRush Late()
	{
		FRush One;
		while (One.Watch({FVector2D(3, 0)}, 0.1) == ECall::Live) {}
		return One;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockDrillCallsTest, "Leverage.Rules.BlockCalls", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBlockDrillCallsTest::RunTest(const FString&)
{
	TestTrue(TEXT("Reaching the spot wins the rush"), Rush(SpotM - 0.3, 0.2).GetCall() == ECall::GotThere);
	TestTrue(TEXT("also when falling onto it"), Rush(SpotM - 0.3, 0.2, true).GetCall() == ECall::GotThere);
	TestTrue(TEXT("Passing beside it does not"), Rush(SpotM, SpotRadiusM + 0.1).GetCall() == ECall::Live);
	TestTrue(TEXT("Going down ends it"), Rush(3, 0, true).GetCall() == ECall::PutDown);
	auto Tread = [](double Y) { return FRush().Watch({FVector2D(3, 0), FBox2D(FVector2D(3, FMath::Min(0.0, Y)), FVector2D(3, FMath::Max(0.0, Y)))}, 0.1); };
	TestTrue(TEXT("A foot on the line of the lane ends it"), Tread(LaneHalfWidthM) == ECall::OutOfLane && Tread(-LaneHalfWidthM) == ECall::OutOfLane);
	TestTrue(TEXT("A foot beside it does not"), Tread(LaneHalfWidthM - 0.1) == ECall::Live);

	FRush Slow;
	double Clock = 0;
	while (Slow.Watch({FVector2D(3, 0)}, 0.1) == ECall::Live && Clock < 20)
	{
		Clock += 0.1;
	}
	TestTrue(TEXT("Time runs out"), Slow.GetCall() == ECall::TooLate && FMath::IsNearlyEqual(Clock, SecondsToGetThere, 0.15) && Slow.SecondsLeft() == 0);
	Slow.Watch({FVector2D(SpotM, 0)}, 0.1);
	TestTrue(TEXT("A call stands"), Slow.GetCall() == ECall::TooLate);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlockDrillMatchTest, "Leverage.Rules.BlockMatch", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FBlockDrillMatchTest::RunTest(const FString&)
{
	const FRush There = Rush(SpotM, 0);
	const FRush Stopped = Late();
	auto Play = [&](TFunctionRef<bool(int32 Rusher)> GetsThere)
	{
		FMatch Match;
		for (int32 Turn = 0; !Match.IsOver() && Turn < 100; ++Turn)
		{
			TestEqual(TEXT("Sides take turns to block"), Match.Blocker(), Turn % 2);
			Match.Record(GetsThere(1 - Match.Blocker()) ? There : Stopped);
		}
		TestEqual(TEXT("Every try has one winner"), Match.Wins(0) + Match.Wins(1), 2 * RushesEach);
		return Match.Winner();
	};
	TestEqual(TEXT("Winning at both ends wins"), Play([](int32 Rusher) { return Rusher == 0; }), 0);
	TestEqual(TEXT("for either side"), Play([](int32 Rusher) { return Rusher == 1; }), 1);
	TestEqual(TEXT("Two good rushers tie"), Play([](int32) { return true; }), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("and so do two good blockers"), Play([](int32) { return false; }), static_cast<int32>(INDEX_NONE));
	return true;
}

#endif
