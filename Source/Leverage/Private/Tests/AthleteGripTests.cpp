#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	constexpr float FrameRates[] = {30.f, 60.f, 120.f};

	constexpr int32 Left = 0;

	/** Lets the tackler, a step away, take hold of the runner low down. His left hand finds a hip or a leg, because the runner's arm on that side is tucked around a ball. His right arm touches nothing, so that he holds on with a single hand. Then everything but the arm that holds is kept still, so that only the hold is tested. */
	void HoldOn(FPairField& Pair)
	{
		Pair.HandBall();
		for (const ESegment Part : {ForearmR, HandR})
		{
			Pair.Tackler->GetPart(Part)->SetCollisionResponseToAllChannels(ECR_Ignore);
		}
		Pair.Tackler->Intent.PadLevel = 1;
		Pair.Run(1);
		Pair.Tackler->Intent.bWrap = true;
		Pair.Run(1);
		// In a tackle a whole body hangs on the hand. A hand of less than a kilogram would shoot away as soon as it slips.
		Pair.Tackler->GetPart(HandL)->SetMassOverrideInKg(NAME_None, 40);
		Pair.Tackler->GetPart(HandL)->SetEnableGravity(false);
		// From here on only the hold keeps it where it is, not an edge that it bumps into.
		for (const ESegment Part : {ForearmL, HandL})
		{
			Pair.Tackler->GetPart(Part)->SetCollisionResponseToAllChannels(ECR_Ignore);
		}
		Pair.Runner->SetActorTickEnabled(false);
		for (int32 Part = 0; Part < Count; ++Part)
		{
			Pair.Runner->GetPart(static_cast<ESegment>(Part))->SetSimulatePhysics(false);
			if (Part != UpperArmL && Part != ForearmL && Part != HandL)
			{
				Pair.Tackler->GetPart(static_cast<ESegment>(Part))->SetSimulatePhysics(false);
			}
		}
		Pair.Run(0.5);
	}

	/** Pulls on the tackler's left hand for a frame. The faster the hand slides, the less it is pulled. */
	void PullHand(FPairField& Pair, const FVector& ForceN)
	{
		UPrimitiveComponent* Hand = Pair.Tackler->GetPart(HandL);
		Hand->AddForce((ForceN - 600 * Hand->GetPhysicsLinearVelocity() * SimUnits::MPerCm) * SimUnits::UEForcePerN);
		Pair.Run(1 / Pair.Rate);
	}

	/** The way along the skin that the hand is on, closest to a direction. */
	FVector AlongTheSkin(const FPairField& Pair, const FVector& Way)
	{
		return FVector::VectorPlaneProject(Way, Pair.Tackler->HoldSpot(Left).GetUnitAxis(EAxis::X)).GetSafeNormal();
	}

	/** How hard the hand holds on along the skin, N. */
	double ForceAlongTheSkin(const FPairField& Pair)
	{
		return FVector::VectorPlaneProject(Pair.Tackler->HoldForceN(Left), Pair.Tackler->HoldSpot(Left).GetUnitAxis(EAxis::X)).Size();
	}

	/** Where on the part it holds the hand has closed, cm. */
	FVector ClosedOn(const FPairField& Pair, int32 Held)
	{
		return Pair.Tackler->HoldSpot(Left).GetRelativeTransform(Pair.Runner->GetPart(static_cast<ESegment>(Held))->GetComponentTransform()).GetLocation();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripSlideTest, "Leverage.Arms.PulledHandSlidesAndResists", PhysicsTestFlags)
bool FGripSlideTest::RunTest(const FString&)
{
	for (const float Rate : FrameRates)
	{
		FPairField Pair(0.65, 40, Rate);
		HoldOn(Pair);

		// From the hip down or from the thigh up, harder and harder. Where the hand closes is up to physics, and it has to get across to the other part.
		const int32 First = Pair.Tackler->HeldPart(Left);
		TestTrue(TEXT("Holds a hip or a thigh"), First == Pelvis || First == ThighR);
		if (First == INDEX_NONE)
		{
			continue;
		}
		const FVector Way = First == Pelvis ? FVector::DownVector : FVector::UpVector;
		const FVector Start = Pair.Tackler->HoldSpot(Left).GetLocation();
		double Pull = 0, SlippedAt = 0, Hardest = 0, Resisted = 0, SlidS = 0, SlidCm = 0;
		TArray<int32> Over = {First};
		while (Pair.Tackler->HeldPart(Left) != INDEX_NONE && Pull < 5000)
		{
			Pull += 300 / Rate;
			PullHand(Pair, AlongTheSkin(Pair, Way) * Pull);
			if (Pair.Tackler->HeldPart(Left) == INDEX_NONE)
			{
				break;
			}
			const double Force = ForceAlongTheSkin(Pair);
			Hardest = FMath::Max(Hardest, Force / Pair.Tackler->HoldLimitN(Left));
			if (Pair.Tackler->IsSlipping(Left))
			{
				SlippedAt = SlippedAt > 0 ? SlippedAt : Pull;
				Resisted += Force / Pair.Tackler->HoldLimitN(Left) / Rate;
				SlidS += 1 / Rate;
				SlidCm = (Pair.Tackler->HoldSpot(Left).GetLocation() - Start) | Way;
			}
			Over.AddUnique(Pair.Tackler->HeldPart(Left));
		}
		FString Names;
		for (const int32 Part : Over)
		{
			Names += FString::Printf(TEXT(" %s"), Segments()[Part].Name);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: slips from %.0f N on, slides %.0f cm in %.1f s over%s, holding %.0f%% of its limit meanwhile and never more than %.0f%%, comes off at %.0f N"), Rate, SlippedAt, SlidCm, SlidS, *Names, 100 * Resisted / FMath::Max(SlidS, 0.001), 100 * Hardest, Pull));
		TestTrue(TEXT("It slides instead of letting go at once"), SlidCm > 15);
		TestTrue(TEXT("on to the next part"), Over.Num() > 1);
		const double Share = Resisted / FMath::Max(SlidS, 0.001);
		TestTrue(TEXT("and goes on resisting"), Share > 0.6);
		TestTrue(TEXT("but with no more than it can hold"), Share < 1.15);
		// The solver limits the two directions along the skin one by one, so for a moment they can add up to more.
		TestTrue(TEXT("and never far above that"), Hardest < 1.45);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripOffTest, "Leverage.Arms.PulledStraightOffLetsGo", PhysicsTestFlags)
bool FGripOffTest::RunTest(const FString&)
{
	for (const float Rate : FrameRates)
	{
		FPairField Pair(0.65, 40, Rate);
		HoldOn(Pair);
		const int32 Held = Pair.Tackler->HeldPart(Left);
		TestTrue(TEXT("Holds a hip or a thigh"), Held == Pelvis || Held == ThighR);
		if (Held == INDEX_NONE)
		{
			continue;
		}
		const double Limit = Pair.Tackler->HoldLimitN(Left);
		// He is kept still, so how far the hold moves in the world is how far it slides, also when it gets to another part.
		const FVector Before = Pair.Tackler->HoldSpot(Left).GetLocation();
		FVector After = Before;
		double Pull = 0;
		while (Pair.Tackler->HeldPart(Left) != INDEX_NONE && Pull < 5000)
		{
			Pull += 300 / Rate;
			After = Pair.Tackler->HoldSpot(Left).GetLocation();
			PullHand(Pair, Pair.Tackler->HoldSpot(Left).GetUnitAxis(EAxis::X) * Pull);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: a hand that can hold %.0f N comes straight off the %s at %.0f N, after slipping %.1f cm"), Rate, Limit, Segments()[Held].Name, Pull, FVector::Dist(Before, After)));
		TestEqual(TEXT("Comes off"), Pair.Tackler->HeldPart(Left), static_cast<int32>(INDEX_NONE));
		TestTrue(TEXT("without sliding far"), FVector::Dist(Before, After) < 8);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripCreepTest, "Leverage.Arms.FirmHoldDoesNotCreep", PhysicsTestFlags)
bool FGripCreepTest::RunTest(const FString&)
{
	for (const float Rate : FrameRates)
	{
		FPairField Pair(0.65, 40, Rate);
		HoldOn(Pair);
		const int32 Held = Pair.Tackler->HeldPart(Left);
		TestTrue(TEXT("Holds a hip or a thigh"), Held == Pelvis || Held == ThighR);
		if (Held == INDEX_NONE)
		{
			continue;
		}
		// Just under the limit, for a long time.
		double Pull = 0;
		auto Lean = [&]
		{
			Pull = FMath::Max(0.0, Pull + (0.9 * Pair.Tackler->HoldLimitN(Left) - ForceAlongTheSkin(Pair)) * 2 / Rate);
			PullHand(Pair, AlongTheSkin(Pair, FVector::DownVector) * Pull);
		};
		for (int32 Frame = 0; Frame < 2 * Rate; ++Frame)
		{
			Lean();
		}
		const FVector Before = ClosedOn(Pair, Held);
		double Force = 0;
		bool bSlipped = false;
		for (int32 Frame = 0; Frame < 4 * Rate; ++Frame)
		{
			Lean();
			Force += ForceAlongTheSkin(Pair) / (4 * Rate);
			bSlipped |= Pair.Tackler->IsSlipping(Left);
		}
		AddInfo(FString::Printf(TEXT("%.0f fps: pulled with %.0f of %.0f N for 4 s, the hold moved %.2f cm"), Rate, Force, Pair.Tackler->HoldLimitN(Left), FVector::Dist(Before, ClosedOn(Pair, Held))));
		TestEqual(TEXT("Still holds the same part"), Pair.Tackler->HeldPart(Left), Held);
		TestFalse(TEXT("Never slipped"), bSlipped);
		TestTrue(TEXT("Did not creep"), FVector::Dist(Before, ClosedOn(Pair, Held)) < 0.1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGripDragTest, "Leverage.Arms.LegsHoldLongerThanAChest", PhysicsTestFlags)
bool FGripDragTest::RunTest(const FString&)
{
	constexpr double HarderN = 600; // each second
	// Two bodies that fall over each other never do it the same way twice, so this compares the sum of several tries.
	double Sum[2] = {0, 0};
	for (const float Rate : FrameRates)
	{
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const bool bLegs = Try % 2 == 1;
			double Held = 0;
			FPairField Pair(0.65, 40 + 90 * (Try / 2), Rate);
			AFootball* Busy = nullptr;
			if (bLegs)
			{
				Pair.Tackler->Intent.PadLevel = 1;
			}
			else
			{
				// One arm is busy with a ball. The other hand is laid on the chest.
				Busy = Pair.Field.World->SpawnActor<AFootball>(Pair.Tackler->GetActorLocation() - Pair.Tackler->GetActorRightVector() * 60, FRotator::ZeroRotator);
				Pair.Tackler->TakeBall(Busy);
			}
			Pair.Run(1);
			Pair.Tackler->Intent.bWrap = true;
			for (int32 Frame = 0; Frame < Rate; ++Frame)
			{
				if (!bLegs && Pair.Tackler->HeldPart(1) != Chest)
				{
					UPrimitiveComponent* Hand = Pair.Tackler->GetPart(HandR);
					const FVector To = Pair.Runner->GetPart(Chest)->GetComponentLocation() - Hand->GetComponentLocation();
					Hand->AddForce(To.GetSafeNormal() * 400 * SimUnits::UEForcePerN);
				}
				Pair.Run(1 / Rate);
			}
			const int32 First = Pair.Tackler->HeldPart(1);
			while (Pair.Tackler->IsWrapping() && Held < 6)
			{
				Pair.Runner->GetPart(Pelvis)->AddForce(Pair.Direction(0) * HarderN * Held * SimUnits::UEForcePerN);
				Pair.Run(1 / Rate);
				Held += 1 / Rate;
			}
			AddInfo(FString::Printf(TEXT("%.0f fps, dragged away with %.0f N more each second: %s stays on for %.2f s"), Rate, HarderN, bLegs ? TEXT("a tackler around the legs") : *FString::Printf(TEXT("a hand on the %s"), First == INDEX_NONE ? TEXT("nothing") : Segments()[First].Name), Held));
			TestEqual(TEXT("Has hold of what it should"), First == Chest, !bLegs);
			Sum[bLegs] += Held;
		}
	}
	TestTrue(TEXT("The one around the legs stays on longer"), Sum[1] > Sum[0] * 1.2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPadsTest, "Leverage.Arms.PadsSpreadAHit", PhysicsTestFlags)
bool FPadsTest::RunTest(const FString&)
{
	// One frame for each physics step, to see the whole blow.
	FPairField Pair(1.1, 40, 240);
	Pair.Run(1);
	const FVector Way = Pair.Direction(0);
	auto Speed = [&Pair, Way] { return FVector::DotProduct(Pair.Runner->CentreOfMassVelocity(), Way) * SimUnits::MPerCm; };
	auto Apart = [&Pair, Way] { return FVector::DotProduct(Pair.Runner->GetPart(Chest)->GetComponentLocation() - Pair.Tackler->GetPart(Chest)->GetComponentLocation(), Way) * SimUnits::MPerCm; };
	Pair.Tackler->Shove(Way, 400);
	TArray<double> Force;
	double Before = Speed(), Nearest = Apart(), Peak = 0;
	Pair.Run(0.6, [&]
	{
		const double Now = Speed();
		Force.Add((Now - Before) * Pair.Rate * Pair.Runner->MassKg);
		Before = Now;
		Peak = FMath::Max(Peak, Force.Last());
		Nearest = FMath::Min(Nearest, Apart());
	});
	// How long he is pushed with at least a fifth of the greatest force, without a break.
	int32 Steps = 0, Longest = 0;
	for (const double Each : Force)
	{
		Steps = Each > Peak * 0.2 ? Steps + 1 : 0;
		Longest = FMath::Max(Longest, Steps);
	}
	AddInfo(FString::Printf(TEXT("Hit at 4 m/s: at most %.1f kN, a blow of %.0f ms, chests never nearer than %.0f cm"), Peak / 1000, Longest * 1000 / Pair.Rate, Nearest * 100));
	TestTrue(TEXT("The blow takes tens of milliseconds"), Longest * 1000 / Pair.Rate > 20);
	TestTrue(TEXT("They do hit each other"), Peak > 2000);
	TestTrue(TEXT("and do not sink into each other"), Nearest > 0.2);
	return true;
}

#endif
