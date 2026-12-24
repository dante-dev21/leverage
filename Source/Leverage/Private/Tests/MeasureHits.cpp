#include "PairField.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	/** Throws one athlete into another who stands still, and follows every physics step: how hard and how long the blow is, and how the body gives. */
	void MeasureHits(const TArray<FString>& Args)
	{
		constexpr float Rate = 240; // one frame for each physics step
		for (const float Ns : {200.f, 400.f, 600.f})
		{
			for (const double Aside : {0.0, 0.2})
			{
				FPairField Pair(1.1, 40, Rate, 0, Aside);
				Pair.HandBall();
				Pair.Run(1);
				Pair.Tackler->Shove(Pair.Direction(0), Ns);
				const FVector Way = Pair.Direction(0);
				auto Yaw = [&Pair](ESegment Part) { return Pair.Runner->GetPart(Part)->GetComponentQuat().GetForwardVector().ToOrientationRotator().Yaw; };
				const double ChestStart = Yaw(Chest), PelvisStart = Yaw(Pelvis);
				TArray<double> Force;
				double Speed = FVector::DotProduct(Pair.Runner->CentreOfMassVelocity(), Way);
				double ChestSpeed = FVector::DotProduct(Pair.Runner->GetPart(Chest)->GetPhysicsLinearVelocity(), Way);
				double Jolt = 0, Twist = 0, Turn = 0, Nod = 0, Hit = 0;
				Pair.Run(0.8, [&]
				{
					const double Now = FVector::DotProduct(Pair.Runner->CentreOfMassVelocity(), Way);
					const double ChestNow = FVector::DotProduct(Pair.Runner->GetPart(Chest)->GetPhysicsLinearVelocity(), Way);
					Force.Add((Now - Speed) * SimUnits::MPerCm * Rate * Pair.Runner->MassKg);
					Jolt = FMath::Max(Jolt, (ChestNow - ChestSpeed) * SimUnits::MPerCm * Rate / SimUnits::GravityMps2);
					Speed = Now;
					ChestSpeed = ChestNow;
					Hit = Hit == 0 && Force.Last() > 300 ? Pair.Clock : Hit;
					if (Hit > 0 && Pair.Clock < Hit + 0.25)
					{
						const double ChestTurn = FMath::UnwindDegrees(Yaw(Chest) - ChestStart);
						Turn = FMath::Abs(ChestTurn) > FMath::Abs(Turn) ? ChestTurn : Turn;
						const double Now2 = FMath::UnwindDegrees(ChestTurn - (Yaw(Pelvis) - PelvisStart));
						Twist = FMath::Abs(Now2) > FMath::Abs(Twist) ? Now2 : Twist;
						Nod = FMath::Max(Nod, FMath::Abs(Pair.Runner->BendDeg(Head)));
					}
				});
				// The blow itself: from the first to the last step in which he is pushed with a fifth of the greatest force.
				double Peak = 0, Push = 0;
				int32 PeakAt = 0;
				for (int32 Step = 0; Step < Force.Num(); ++Step)
				{
					PeakAt = Force[Step] > Peak ? Step : PeakAt;
					Peak = FMath::Max(Peak, Force[Step]);
				}
				int32 From = PeakAt, To = PeakAt;
				for (; From > 0 && Force[From - 1] > Peak * 0.2; --From) {}
				for (; To < Force.Num() - 1 && Force[To + 1] > Peak * 0.2; ++To) {}
				for (int32 Step = From; Step <= To; ++Step)
				{
					Push += Force[Step] / Rate;
				}
				UE_LOG(LogTemp, Display, TEXT("MEASURE thrown in at %.0f m/s, %.0f cm aside: peak %.1f kN, blow of %.0f Ns in %.0f ms, chest jolted %.0f g, chest turns %.0f deg, %.0f of them against the hips, neck bends to %.0f deg, carrier %s"),
					Ns / 100, Aside * 100, Peak / 1000, Push, (To - From + 1) * 1000 / Rate, Jolt, Turn, Twist, Nod, Pair.Runner->IsUp() ? TEXT("up") : TEXT("down"));
			}
		}
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureHitsCommand(TEXT("lev.MeasureHits"), TEXT("lev.MeasureHits [quit]: how hard and how long the blow is when two athletes collide, and how the body gives."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureHits));
}

#endif
