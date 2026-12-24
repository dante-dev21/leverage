#include "Misc/AutomationTest.h"
#include "OneOnOne.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace OneOnOne;

namespace
{
	FCarry Run(double X, double Y, bool bDown = false, bool bHasBall = true)
	{
		FCarry Carry;
		Carry.Watch({FVector2D(X, Y), FBox2D(ForceInit), bDown, bHasBall}, 0.1);
		return Carry;
	}

	/** The ball is somewhere, and a foot comes down somewhere else. */
	ECall Step(const FVector2D& Ball, const FVector2D& Foot)
	{
		return FCarry().Watch({Ball, FBox2D(FVector2D::ZeroVector, FVector2D::ZeroVector) + Foot}, 0.1);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOneOnOneCallsTest, "Leverage.Rules.Calls", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOneOnOneCallsTest::RunTest(const FString&)
{
	TestTrue(TEXT("Crossing the goal line scores"), Run(LaneLengthM + 0.1, 0).GetCall() == ECall::Touchdown);
	TestNearlyEqual(TEXT("for the whole lane and no more"), Run(LaneLengthM + 3, 0).Yards(), 20.0, 0.001);
	TestTrue(TEXT("Going out over the corner does not"), Step(FVector2D(LaneLengthM + 0.1, LaneHalfWidthM - 0.1), FVector2D(LaneLengthM - 0.2, LaneHalfWidthM + 0.1)) == ECall::OutOfBounds);
	TestTrue(TEXT("nor does passing beside the goal line"), Run(LaneLengthM + 0.1, LaneHalfWidthM + 0.1).GetCall() == ECall::Live);
	TestTrue(TEXT("unless he is standing in the end zone"), Step(FVector2D(LaneLengthM + 0.2, LaneHalfWidthM + 0.1), FVector2D(LaneLengthM + 0.2, LaneHalfWidthM - 0.2)) == ECall::Touchdown);
	TestTrue(TEXT("A foot on the sideline is out"), Step(FVector2D(5, 4.6), FVector2D(5, LaneHalfWidthM - 0.05)) == ECall::OutOfBounds);
	TestTrue(TEXT("on either side"), Step(FVector2D(5, -4.6), FVector2D(5, 0.05 - LaneHalfWidthM)) == ECall::OutOfBounds);
	TestTrue(TEXT("A foot beside it is not, though the ball is over it"), Step(FVector2D(5, LaneHalfWidthM + 0.1), FVector2D(5, LaneHalfWidthM - 0.1)) == ECall::Live);
	TestTrue(TEXT("Stepping on the back line is out"), Step(FVector2D(-4, 0), FVector2D(BackLineM, 0)) == ECall::OutOfBounds);
	TestTrue(TEXT("Going down ends it"), Run(5, 0, true).GetCall() == ECall::Tackled);
	TestNearlyEqual(TEXT("where the carrier fell"), Run(5 * MPerYard, 0, true).Yards(), 5.0, 0.001);
	TestTrue(TEXT("Falling over the line still scores"), Run(LaneLengthM + 0.1, 0, true).GetCall() == ECall::Touchdown);
	TestTrue(TEXT("and so does getting only the ball there"), Step(FVector2D(LaneLengthM + 0.1, 0), FVector2D(LaneLengthM - 0.5, 0)) == ECall::Touchdown);
	TestTrue(TEXT("Losing the ball ends it"), Run(5, 0, false, false).GetCall() == ECall::Fumble);
	TestEqual(TEXT("for nothing"), Run(5, 0, false, false).Yards(), 0.0);

	FCarry Pushed;
	Pushed.Watch({FVector2D(6, 0)}, 0.1);
	Pushed.Watch({FVector2D(4, 0), FBox2D(ForceInit), true}, 0.1);
	TestNearlyEqual(TEXT("Being driven back does not cost forward progress"), Pushed.Yards(), 6 / MPerYard, 0.001);
	Pushed.Watch({FVector2D(LaneLengthM + 1, 0)}, 0.1);
	TestTrue(TEXT("A call stands"), Pushed.GetCall() == ECall::Tackled);

	FCarry Stuck;
	double Clock = 0;
	while (Stuck.Watch({FVector2D(3, 0)}, 0.1) == ECall::Live && Clock < 20)
	{
		Clock += 0.1;
	}
	TestTrue(TEXT("Going nowhere brings the whistle"), Stuck.GetCall() == ECall::NoProgress && FMath::IsNearlyEqual(Clock, StallSeconds, 0.3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOneOnOneMatchTest, "Leverage.Rules.Match", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FOneOnOneMatchTest::RunTest(const FString&)
{
	const FCarry Score = Run(LaneLengthM + 0.1, 0);
	const FCarry Long = Run(15, 0, true);
	const FCarry Short = Run(2, 0, true);
	auto Play = [&](const FCarry& First, const FCarry& Second)
	{
		FMatch Match;
		for (int32 Turn = 0; !Match.IsOver() && Turn < 100; ++Turn)
		{
			TestEqual(TEXT("Sides take turns"), Match.Carrier(), Turn % 2);
			Match.Record(Turn % 2 ? Second : First);
		}
		TestEqual(TEXT("Both sides get the same number of carries"), Match.Side(0).Carries, Match.Side(1).Carries);
		return Match.Winner();
	};
	TestEqual(TEXT("Touchdowns win"), Play(Long, Score), 1);
	TestEqual(TEXT("Yards break a tie"), Play(Long, Short), 0);
	TestEqual(TEXT("Only whole yards count, carry by carry"), Play(Run(4.9 * MPerYard, 0, true), Run(4.1 * MPerYard, 0, true)), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Equal is a tie"), Play(Short, Short), static_cast<int32>(INDEX_NONE));
	return true;
}

#endif
