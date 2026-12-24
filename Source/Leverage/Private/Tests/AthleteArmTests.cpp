#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float Rates[] = {30.f, 60.f, 120.f};

	FVector ForceN(const FVector& Newtons) { return Newtons * SimUnits::UEForcePerN; }

	/** Where a hand is in the space of another athlete's trunk, cm. */
	FVector HandAt(const AAthlete& Of, ESegment Hand, const AAthlete& On)
	{
		return On.GetPart(Abdomen)->GetComponentTransform().InverseTransformPositionNoScale(Of.GetPart(Hand)->GetComponentLocation());
	}

	double BallFromRibs(const FPairField& Pair)
	{
		return FVector::Dist(Pair.Ball->GetActorLocation(), Pair.Runner->GetPart(Chest)->GetComponentLocation());
	}

	/** Lets the tackler, a step away, take hold of the runner. */
	void Wrap(FPairField& Pair, float PadLevel = 0)
	{
		Pair.Run(1);
		Pair.Tackler->Intent.bWrap = true;
		Pair.Tackler->Intent.PadLevel = PadLevel;
		Pair.Run(1);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsCarryTest, "Leverage.Arms.KeepsBallThroughShoves", PhysicsTestFlags)
bool FArmsCarryTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Farthest = 0;
		for (int32 Direction = 0; Direction < 4; ++Direction)
		{
			const bool bLeft = Direction % 2 == 1;
			FPairField Pair(6, 130, Rate);
			TestTrue(TEXT("Takes the ball"), Pair.HandBall(bLeft));
			TestFalse(TEXT("One ball is enough"), Pair.Runner->TakeBall(Pair.Ball));
			Pair.Run(1);
			const FVector Side = Pair.Runner->GetPart(Chest)->GetComponentTransform().InverseTransformPositionNoScale(Pair.Ball->GetActorLocation());
			TestTrue(TEXT("Tucks it under the arm it was next to"), Side.Y * (bLeft ? -1 : 1) > 10 && Side.X > 0);
			Pair.Runner->Shove(Pair.Direction(90 * Direction), 60);
			Pair.Run(3, [&] { Farthest = FMath::Max(Farthest, BallFromRibs(Pair)); });
			TestTrue(TEXT("Still has the ball"), Pair.Runner->GetBall() == Pair.Ball && Pair.Ball->IsHeld());
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, 60 Ns from four sides: the ball never got further than %.0f cm from the middle of the chest"), Rate, Farthest));
		TestTrue(TEXT("The ball stays tucked against the ribs"), Farthest < 38);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsFumbleTest, "Leverage.Arms.LosesBallBeyondItsGrip", PhysicsTestFlags)
bool FArmsFumbleTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		// Somebody rips at the ball, straight away from the body, harder and harder.
		FPairField Pair(6, 40, Rate);
		Pair.HandBall();
		Pair.Run(1);
		const double Grip = Pair.Runner->Profile.BallGripN;
		double Pull = 0;
		while (Pair.Runner->GetBall() && Pull < Grip * 3)
		{
			Pull += 400 / Rate;
			const FVector Way = Pair.Runner->GetPart(Chest)->GetForwardVector();
			Pair.Ball->GetBody()->AddForce(ForceN(Way * Pull));
			Pair.Runner->GetPart(Chest)->AddForce(ForceN(-Way * Pull)); // so that it tests the grip, not the balance
			Pair.Run(1 / Rate);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: ripped loose at %.0f N, for a grip of %.0f N"), Rate, Pull, Grip));
		TestTrue(TEXT("The grip is the limit"), Pull > Grip * 0.75 && Pull < Grip * 1.5);
		TestFalse(TEXT("The ball knows it is loose"), Pair.Ball->IsHeld());
		Pair.Run(4);
		TestTrue(TEXT("The loose ball falls to the ground"), Pair.Ball->GetActorLocation().Z < 40);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsCoverTest, "Leverage.Arms.CoveringHoldsTheBallTighter", PhysicsTestFlags)
bool FArmsCoverTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Loose[2];
		for (const bool bCover : {false, true})
		{
			FPairField Pair(6, 40, Rate);
			Pair.HandBall();
			Pair.Runner->Intent.PadLevel = bCover ? 0.6f : 0.f;
			Pair.Run(1.5);
			double& Pull = Loose[bCover];
			for (Pull = 0; Pair.Runner->GetBall() && Pull < Pair.Runner->Profile.BallGripN * 4;)
			{
				Pull += 400 / Rate;
				const FVector Way = Pair.Runner->GetPart(Chest)->GetForwardVector();
				Pair.Ball->GetBody()->AddForce(ForceN(Way * Pull));
				Pair.Runner->GetPart(Chest)->AddForce(ForceN(-Way * Pull));
				Pair.Run(1 / Rate);
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: ripped loose at %.0f N with one arm, %.0f N with a hand over the ball"), Rate, Loose[0], Loose[1]));
		TestTrue(TEXT("Two hands hold tighter"), Loose[1] > Loose[0] * 1.2);
		TestTrue(TEXT("But not without limit"), Loose[1] < Loose[0] * 2.5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsLooseBallTest, "Leverage.Arms.LooseBallIsJustABall", PhysicsTestFlags)
bool FArmsLooseBallTest::RunTest(const FString&)
{
	FPairField Pair(6, 40);
	Pair.HandBall();
	Pair.Run(1);
	Pair.Runner->DropBall();
	TestTrue(TEXT("Empty hands"), !Pair.Runner->GetBall() && !Pair.Ball->IsHeld());

	// Throw it back at every part it used to pass through.
	const FVector Front = Pair.Direction(180);
	for (const ESegment Part : {Chest, Abdomen, Pelvis, ThighR, UpperArmR})
	{
		const FVector Target = Pair.Runner->GetPart(Part)->GetComponentLocation();
		Pair.Ball->SetActorLocation(Target + Front * 60, false, nullptr, ETeleportType::TeleportPhysics);
		Pair.Ball->Launch(-Front * 600, 0);
		double Deepest = 1000;
		Pair.Run(0.25, [&] { Deepest = FMath::Min(Deepest, FVector::DotProduct(Pair.Ball->GetActorLocation() - Target, Front)); });
		TestTrue(FString::Printf(TEXT("Bounces off the %s"), Segments()[Part].Name), Deepest > 0);
	}

	// Taking and dropping it over and over leaves nothing behind.
	for (int32 Time = 0; Time < 3; ++Time)
	{
		TestTrue(TEXT("Can take it again"), Pair.Runner->TakeBall(Pair.Ball));
		Pair.Run(0.5);
		Pair.Runner->DropBall();
	}
	TInlineComponentArray<UActorComponent*> Links(Pair.Runner);
	TestEqual(TEXT("Only the joints are left"), Links.FilterByPredicate([](const UActorComponent* Component) { return Component->GetClass()->GetName() == TEXT("PhysicsConstraintComponent"); }).Num(), Count - 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsReachTest, "Leverage.Arms.HoldsNothingItCannotReach", PhysicsTestFlags)
bool FArmsReachTest::RunTest(const FString&)
{
	auto Most = [](FPairField& Pair)
	{
		Pair.Run(1);
		Pair.Tackler->Intent.bWrap = true;
		int32 Hands = 0;
		Pair.Run(3, [&] { Hands = FMath::Max(Hands, Pair.Tackler->HandsHolding()); });
		return Hands;
	};
	for (const float Yaw : {0.f, 130.f})
	{
		FPairField TooFar(1.35, Yaw);
		TestEqual(TEXT("Out of reach"), Most(TooFar), 0);
		TestTrue(TEXT("Reaching for nobody does not upset the balance"), TooFar.Tackler->IsUp() && TooFar.Tackler->StepsTaken() == 0);
		FPairField Behind(-0.7, Yaw);
		TestEqual(TEXT("Behind the back"), Most(Behind), 0);
		FPairField Beside(0, Yaw, 60, 0, 0.8);
		TestEqual(TEXT("Straight to the side"), Most(Beside), 0);
	}
	FPairField Idle(0.65);
	Idle.Run(3);
	TestFalse(TEXT("Nobody is held without being asked to"), Idle.Tackler->IsWrapping());
	TestNull(TEXT("Holds nobody"), Idle.Tackler->GetHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsWrapTest, "Leverage.Arms.BothHandsTakeHold", PhysicsTestFlags)
bool FArmsWrapTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		for (const float Yaw : {0.f, 130.f})
		{
			double High = 0;
			for (const float PadLevel : {0.f, 1.f})
			{
				FPairField Pair(0.65, Yaw, Rate, Yaw);
				double First = 0, Both = 0;
				Pair.Each = [&]
				{
					const int32 Hands = Pair.Tackler->HandsHolding();
					First = First == 0 && Hands > 0 ? Pair.Clock : First;
					Both = Both == 0 && Hands > 1 ? Pair.Clock : Both;
				};
				Wrap(Pair, PadLevel);
				const FVector Left = HandAt(*Pair.Tackler, HandL, *Pair.Runner);
				const FVector Right = HandAt(*Pair.Tackler, HandR, *Pair.Runner);
				const double Height = (Pair.Tackler->GetPart(HandL)->GetComponentLocation().Z + Pair.Tackler->GetPart(HandR)->GetComponentLocation().Z) * 0.5;
				AddInfo(FString::Printf(TEXT("%.0f fps, turned %.0f deg, pad level %.0f: first hand after %.2f s, both after %.2f s, hands %.0f cm high"), Rate, Yaw, PadLevel, First - 1, Both - 1, Height));
				TestEqual(TEXT("Both hands hold"), Pair.Tackler->HandsHolding(), 2);
				TestTrue(TEXT("Holds the one in front"), Pair.Tackler->IsWrapping() && Pair.Tackler->GetHeld() == Pair.Runner);
				TestTrue(TEXT("Within a second"), Both > 1 && Both < 1.8);
				TestTrue(TEXT("The hands are against the body"), FMath::Max(Left.Size2D(), Right.Size2D()) < 45);
				if (PadLevel > 0)
				{
					TestTrue(TEXT("A low tackler holds on lower"), Height < High - 12);
				}
				High = Height;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsTouchTest, "Leverage.Arms.HoldsOnlyWhatItTouched", PhysicsTestFlags)
bool FArmsTouchTest::RunTest(const FString&)
{
	// Goes over every closed hand of the tackler: whom it holds, and how far from the hand, cm.
	bool bRightOne = true;
	double Worst = 0;
	auto Check = [&](const FPairField& Pair)
	{
		Pair.Tackler->ForEachComponent<UPhysicsConstraintComponent>(false, [&](const UPhysicsConstraintComponent* Link)
		{
			if (Link->GetName().EndsWith(TEXT("Joint")))
			{
				return;
			}
			UPrimitiveComponent* Hand;
			UPrimitiveComponent* Theirs;
			FName Bone;
			const_cast<UPhysicsConstraintComponent*>(Link)->GetConstrainedComponents(Hand, Bone, Theirs, Bone);
			bRightOne &= Theirs && Theirs->GetOwner() == Pair.Tackler->GetHeld();
			const FVector Spot = Hand->GetComponentTransform().TransformPositionNoScale(Link->ConstraintInstance.GetRefFrame(EConstraintFrame::Frame1).GetLocation());
			FVector Nearest;
			Worst = FMath::Max<double>(Worst, Hand->GetClosestPointOnCollision(Spot, Nearest));
		});
	};

	// In a hard hit at a low frame rate, a hand can be thrown off again before it gets to close.
	int32 Holds = 0;
	for (const double Turn : {0.0, 60.0, -60.0, 180.0})
	{
		for (const double Aside : {-0.2, 0.0, 0.2})
		{
			FPairField Pair(1.2, 40, 30, Turn, Aside);
			Pair.HandBall();
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			Pair.Tackler->Shove(Pair.Direction(0), 450);
			bool bHeld = false;
			Pair.Run(3, [&]
			{
				Check(Pair);
				bHeld |= Pair.Tackler->IsWrapping();
			});
			Holds += bHeld;
		}
	}
	AddInfo(FString::Printf(TEXT("30 fps, tackled at 4.5 m/s: %d of 12 got hold, of a spot never more than %.1f cm from the hand"), Holds, Worst));
	TestTrue(TEXT("Still gets hold"), Holds > 8);
	TestTrue(TEXT("The hand is where it holds"), Worst < 4);

	// Someone else gets nearer in the very frame between the touch and the grip. A first try tells which frame that is.
	auto Reach = [](FPairField& Pair)
	{
		Pair.Run(1);
		Pair.Tackler->Intent.bWrap = true;
	};
	int32 Frames = 0;
	FPairField First(0.65, 40);
	for (Reach(First); !First.Tackler->IsWrapping() && Frames < 120; ++Frames)
	{
		First.Run(1 / First.Rate);
	}
	TestTrue(TEXT("Gets hold when alone with him"), First.Tackler->IsWrapping());
	FPairField Pair(0.65, 40);
	Reach(Pair);
	Pair.Run((Frames - 1) / Pair.Rate);
	Pair.Field.World->SpawnActor<AAthlete>(Pair.Tackler->GetActorLocation() + Pair.Direction(20) * 45 + FVector(0, 0, 300), Pair.Facing);
	Pair.Run(0.5, [&] { Check(Pair); });
	TestTrue(TEXT("Holds the one it says it holds"), bRightOne);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsFallenTest, "Leverage.Arms.FallenTacklerKeepsReaching", PhysicsTestFlags)
bool FArmsFallenTest::RunTest(const FString&)
{
	// Hard tackles, many of them off to one side. The tackler loses his hold or never gets one, and lands beside his man or on top of him.
	for (const float Rate : Rates)
	{
		int32 Down = 0, Empty = 0, Late = 0, Total = 0;
		bool bGrabsLimp = false;
		for (const double Turn : {0.0, 60.0, 180.0})
		{
			for (const double Aside : {-0.5, -0.25, 0.0, 0.25, 0.5})
			{
				FPairField Pair(1.3, 40, Rate, Turn, Aside);
				Pair.HandBall();
				Pair.Run(1);
				Pair.Tackler->Intent.bWrap = true;
				Pair.Tackler->Intent.PadLevel = 1;
				Pair.Tackler->Shove(Pair.Direction(0), 450);
				bool bEmpty = false, bLate = false;
				Pair.Run(3.5, [&, bWasUp = true]() mutable
				{
					const bool bHolds = Pair.Tackler->IsWrapping();
					bEmpty |= bWasUp && !Pair.Tackler->IsUp() && !bHolds;
					bLate |= bEmpty && bHolds;
					bWasUp = Pair.Tackler->IsUp();
				});
				++Total;
				Down += !Pair.Tackler->IsUp();
				Empty += bEmpty;
				Late += bLate;
				int32 Hands = Pair.Tackler->HandsHolding();
				Pair.Run(1, [&]
				{
					bGrabsLimp |= Pair.Tackler->HandsHolding() > Hands;
					Hands = Pair.Tackler->HandsHolding();
				});
			}
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, tackled at 4.5 m/s from straight ahead and aside: %d of %d tacklers fell, %d of them without a hold, and %d of those still got one"), Rate, Down, Total, Empty, Late));
		TestEqual(TEXT("All of them fall"), Down, Total);
		TestTrue(TEXT("Some who fall without a hold still get one"), Late >= 2);
		TestFalse(TEXT("Nobody grabs again once limp"), bGrabsLimp);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsPullTest, "Leverage.Arms.FallingTacklerPullsDown", PhysicsTestFlags)
bool FArmsPullTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Dragged[2];
		for (const bool bHold : {false, true})
		{
			FPairField Pair(0.65, 130, Rate);
			Wrap(Pair);
			if (!bHold)
			{
				Pair.Tackler->Intent.bWrap = false;
				Pair.Run(0.1);
			}
			const double Start = Pair.Runner->CentreOfMass().Z;
			const FVector Spot = Pair.Runner->CentreOfMass();
			Pair.Tackler->Shove(Pair.Direction(180), 250);
			int32 Hands = 2;
			Pair.Run(1.5, [&] { Hands = FMath::Min(Hands, Pair.Tackler->HandsHolding()); });
			Dragged[bHold] = FVector::DotProduct(Pair.Runner->CentreOfMass() - Spot, Pair.Direction(180));
			AddInfo(FString::Printf(TEXT("%.0f fps, tackler shoved backwards by 250 Ns, %s: the other is dragged %.0f cm and drops %.0f cm"), Rate, bHold ? TEXT("holding on") : TEXT("not holding"), Dragged[bHold], Start - Pair.Runner->CentreOfMass().Z));
			TestFalse(TEXT("The tackler falls"), Pair.Tackler->IsUp());
			TestEqual(TEXT("Only a held athlete goes down with him"), Pair.Runner->IsUp(), !bHold);
			if (bHold)
			{
				TestTrue(TEXT("Hangs on while falling"), Hands > 0 && Pair.Tackler->GetHeld() == Pair.Runner);
			}
		}
		TestTrue(TEXT("The hold really pulls"), Dragged[1] > Dragged[0] + 30);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsBreakTest, "Leverage.Arms.HoldBreaksAtItsLimit", PhysicsTestFlags)
bool FArmsBreakTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double Broke[2];
		for (const bool bStrong : {false, true})
		{
			FPairField Pair(0.65, 40, Rate);
			Pair.Tackler->Profile.GripForceN = bStrong ? 2400 : 1200;
			Wrap(Pair);
			TestEqual(TEXT("Holds with both hands"), Pair.Tackler->HandsHolding(), 2);

			// Pull the two trunks apart, harder and harder.
			double Pull = 0;
			while (Pair.Tackler->IsWrapping() && Pull < 6000)
			{
				Pull += 2500 / Rate;
				const FVector Way = (Pair.Runner->CentreOfMass() - Pair.Tackler->CentreOfMass()).GetSafeNormal2D();
				Pair.Runner->GetPart(Chest)->AddForce(ForceN(Way * Pull));
				Pair.Tackler->GetPart(Chest)->AddForce(ForceN(-Way * Pull));
				Pair.Run(1 / Rate);
			}
			Broke[bStrong] = Pull;
			AddInfo(FString::Printf(TEXT("%.0f fps: a grip of %.0f N was pulled off by %.0f N"), Rate, Pair.Tackler->Profile.GripForceN, Pull));
			TestTrue(TEXT("Lets go when pulled too hard"), Pull < 6000);
		}
		TestTrue(TEXT("A stronger grip holds more"), Broke[1] > Broke[0] * 1.3);

		// One free hand with hardly any grip loses its hold again and again, but always needs a moment before the next try.
		FPairField Weak(0.65, 40, Rate);
		Weak.HandBall();
		Weak.Runner->Profile.GripForceN = 100;
		Weak.Run(1);
		Weak.Runner->Intent.bWrap = true;
		int32 Holds = 0;
		double Lost = -1, Shortest = 100;
		bool bBefore = false;
		Weak.Run(4, [&]
		{
			const bool bNow = Weak.Runner->IsWrapping();
			if (bNow && !bBefore)
			{
				++Holds;
				Shortest = Lost > 0 ? FMath::Min(Shortest, Weak.Clock - Lost) : Shortest;
			}
			Lost = bBefore && !bNow ? Weak.Clock : Lost;
			bBefore = bNow;
		});
		AddInfo(FString::Printf(TEXT("%.0f fps: a hand with a grip of 50 N took hold %d times in 4 s, never sooner than %.2f s after losing it"), Rate, Holds, Shortest));
		TestTrue(TEXT("Tries again"), Holds > 1);
		TestTrue(TEXT("But not straight away"), Shortest > 0.45);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsReleaseTest, "Leverage.Arms.LetsGo", PhysicsTestFlags)
bool FArmsReleaseTest::RunTest(const FString&)
{
	FPairField Pair(0.65, 130);
	Wrap(Pair);
	TestTrue(TEXT("Holds"), Pair.Tackler->IsWrapping());
	Pair.Tackler->Intent.bWrap = false;
	Pair.Run(0.05);
	TestTrue(TEXT("Lets go when told to"), !Pair.Tackler->IsWrapping() && !Pair.Tackler->GetHeld());
	const FVector Spot = Pair.Tackler->CentreOfMass();
	Pair.Runner->Shove(Pair.Direction(0), 200);
	Pair.Run(1.5);
	AddInfo(FString::Printf(TEXT("After letting go, 200 Ns moves the runner away and the tackler %.0f cm"), FVector::Dist2D(Spot, Pair.Tackler->CentreOfMass())));
	TestTrue(TEXT("The tackler is not dragged along"), Pair.Tackler->IsUp() && FVector::Dist2D(Spot, Pair.Tackler->CentreOfMass()) < 15);

	// Whoever holds or is held can leave the field at any moment.
	for (const bool bTacklerLeaves : {false, true})
	{
		FPairField Leaving(0.65, 40);
		Leaving.HandBall();
		Wrap(Leaving);
		TestTrue(TEXT("Holds the ball carrier"), Leaving.Tackler->IsWrapping() && Leaving.Runner->GetBall());
		AAthlete* Stays = bTacklerLeaves ? Leaving.Runner : Leaving.Tackler;
		(bTacklerLeaves ? Leaving.Tackler : Leaving.Runner)->Destroy();
		TestEqual(TEXT("Whoever is holding is holding somebody"), Stays->IsWrapping(), Stays->GetHeld() != nullptr);
		Leaving.Run(1);
		TestFalse(TEXT("Holds nobody any more"), Stays->IsWrapping());
		TestEqual(TEXT("The ball is loose once its carrier is gone"), Leaving.Ball->IsHeld(), bTacklerLeaves);
	}
	FPairField Gone(6);
	Gone.HandBall();
	Gone.Run(0.5);
	Gone.Ball->Destroy();
	Gone.Run(0.5);
	TestNull(TEXT("A ball that is gone is not carried"), Gone.Runner->GetBall());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsBusyTest, "Leverage.Arms.BallArmDoesNotWrap", PhysicsTestFlags)
bool FArmsBusyTest::RunTest(const FString&)
{
	for (const bool bLeft : {false, true})
	{
		FPairField Pair(0.65, 40);
		Pair.HandBall(bLeft);
		Pair.Run(1);
		Pair.Runner->Intent.bWrap = true;
		int32 Most = 0;
		Pair.Run(1.5, [&] { Most = FMath::Max(Most, Pair.Runner->HandsHolding()); });
		TestEqual(TEXT("Only the free hand holds"), Most, 1);
		TestTrue(TEXT("Keeps the ball"), Pair.Runner->GetBall() != nullptr);

		// Already holding with both hands, the ball goes to one of them and the other keeps its hold.
		FPairField Full(0.65, 40);
		Full.Run(1);
		Full.Runner->Intent.bWrap = true;
		Full.Run(1);
		TestEqual(TEXT("Holds with both hands first"), Full.Runner->HandsHolding(), 2);
		TestTrue(TEXT("Takes the ball"), Full.HandBall(bLeft));
		TestEqual(TEXT("One hand lets go"), Full.Runner->HandsHolding(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsMeetTest, "Leverage.Arms.FreeHandMeetsContact", PhysicsTestFlags)
bool FArmsMeetTest::RunTest(const FString&)
{
	auto HandAhead = [](const AAthlete& Athlete, ESegment Hand)
	{
		return Athlete.GetPart(Chest)->GetComponentTransform().InverseTransformPositionNoScale(Athlete.GetPart(Hand)->GetComponentLocation()).X;
	};
	FPairField Near(0.95, 130);
	Near.HandBall();
	Near.Run(1);
	FPairField Alone(4, 130);
	Alone.HandBall();
	Alone.Run(1);
	AddInfo(FString::Printf(TEXT("The carrier's free hand is %.0f cm ahead of the chest with someone 0.95 m away, %.0f cm when alone"), HandAhead(*Near.Runner, HandL), HandAhead(*Alone.Runner, HandL)));
	TestTrue(TEXT("The free hand comes up"), HandAhead(*Near.Runner, HandL) > HandAhead(*Alone.Runner, HandL) + 20);
	TestTrue(TEXT("Standing still, nobody else raises a hand"), HandAhead(*Near.Tackler, HandL) < 30);
	Near.Run(2);
	TestTrue(TEXT("Nobody is pushed over by it"), Near.Runner->IsUp() && Near.Tackler->IsUp());

	// About to run into someone, both hands come up.
	FPairField Crash(1.3, 130);
	Crash.Run(1);
	Crash.Tackler->Shove(Crash.Direction(0), 120);
	double Ahead[2] = {0, 0};
	Crash.Run(0.8, [&]
	{
		Ahead[0] = FMath::Max(Ahead[0], HandAhead(*Crash.Tackler, HandL));
		Ahead[1] = FMath::Max(Ahead[1], HandAhead(*Crash.Tackler, HandR));
	});
	AddInfo(FString::Printf(TEXT("Shoved towards someone by 120 Ns, the hands come up to %.0f and %.0f cm ahead of the chest"), Ahead[0], Ahead[1]));
	TestTrue(TEXT("Both hands come up"), FMath::Min(Ahead[0], Ahead[1]) > 30);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsJointsTest, "Leverage.Arms.JointsStayHumanInAWrap", PhysicsTestFlags)
bool FArmsJointsTest::RunTest(const FString&)
{
	for (const float Rate : Rates)
	{
		double WorstBend = 0, WorstGap = 0;
		const TCHAR* BendName = TEXT("none");
		const TCHAR* GapName = TEXT("none");
		for (const float ImpulseNs : {200.f, 400.f})
		{
			FPairField Pair(1.3, 40, Rate);
			Pair.HandBall();
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			Pair.Tackler->Shove(Pair.Direction(0), ImpulseNs);
			Pair.Run(3, [&]
			{
				for (const AAthlete* Athlete : {Pair.Tackler, Pair.Runner})
				{
					for (int32 Index = 1; Index < Count; ++Index)
					{
						const FSegmentPlan& Plan = Segments()[Index];
						const double Bend = Athlete->BendDeg(static_cast<ESegment>(Index));
						const double Over = FMath::Max(Bend - Plan.BendMaxDeg, Plan.BendMinDeg - Bend);
						if (Plan.SideDeg < 5 && Over > WorstBend)
						{
							WorstBend = Over;
							BendName = Plan.Name;
						}
						const FVector OnChild = Athlete->GetPart(static_cast<ESegment>(Index))->GetComponentTransform().TransformPositionNoScale((Plan.Joint - Plan.Centre) * 100);
						const FVector OnParent = Athlete->GetPart(static_cast<ESegment>(Plan.Parent))->GetComponentTransform().TransformPositionNoScale((Plan.Joint - Segments()[Plan.Parent].Centre) * 100);
						if (FVector::Dist(OnChild, OnParent) > WorstGap)
						{
							WorstGap = FVector::Dist(OnChild, OnParent);
							GapName = Plan.Name;
						}
					}
				}
			});
		}
		AddInfo(FString::Printf(TEXT("%.0f fps, tackled at 2 and 4 m/s: worst knee or elbow overshoot %.1f deg (%s), worst joint gap %.2f cm (%s)"), Rate, WorstBend, BendName, WorstGap, GapName));
		TestTrue(TEXT("Knees and elbows never bend backwards"), WorstBend < 8);
		TestTrue(TEXT("Joints stay together"), WorstGap < 1.5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmsTackleTest, "Leverage.Arms.TackleIgnoresFrameRate", PhysicsTestFlags)
bool FArmsTackleTest::RunTest(const FString&)
{
	// Slow arrivals are held up, fast ones bring the carrier down, whatever the frame rate.
	for (const float ImpulseNs : {60.f, 300.f})
	{
		double First[3];
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FPairField Pair(1.2, 130, Rates[Index]);
			Pair.HandBall();
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			Pair.Tackler->Shove(Pair.Direction(0), ImpulseNs);
			First[Index] = 0;
			Pair.Run(3, [&] { First[Index] = First[Index] == 0 && Pair.Tackler->IsWrapping() ? Pair.Clock - 1 : First[Index]; });
			AddInfo(FString::Printf(TEXT("%.0f Ns towards the carrier at %.0f fps: first hold after %.2f s, carrier %s, ball %s"), ImpulseNs, Rates[Index], First[Index], Pair.Runner->IsUp() ? TEXT("up") : TEXT("down"), Pair.Runner->GetBall() ? TEXT("kept") : TEXT("lost")));
			TestTrue(TEXT("Gets hold"), First[Index] > 0);
			TestEqual(TEXT("The carrier goes down only when hit fast"), Pair.Runner->IsUp(), ImpulseNs < 200);
		}
		TestTrue(TEXT("Takes hold at the same moment"), FMath::Max3(First[0], First[1], First[2]) - FMath::Min3(First[0], First[1], First[2]) < 0.2);
	}
	return true;
}

#endif
