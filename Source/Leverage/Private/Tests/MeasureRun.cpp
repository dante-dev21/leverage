#include "Athlete.h"
#include "AthleteParts.h"
#include "SimUnits.h"
#include "TestField.h"
#include "ToolFile.h"
#include "Misc/FileHelper.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	/** Runs one athlete through a drill in its own world and keeps notes. Metres and seconds. */
	struct FDrill
	{
		FTestField Field;
		AAthlete* Athlete;
		float Rate;
		FRotator Facing;
		double Clock = 0;
		TArray<FString>* Trace = nullptr;

		// Notes on how it moves, added up while bNoting.
		bool bNoting = false;
		double Noted = 0, SpeedSum = 0, Skate = 0, SkateTime = 0, Air = 0, Help = 0, Lean = 0, Low = MAX_dbl, High = -MAX_dbl, Knee = 0;
		int32 Contacts = 0;
		bool bDownBefore[2] = {true, true};

		FDrill(float InRate, float Yaw, float Wait, TArray<FString>* InTrace = nullptr) : Rate(InRate), Facing(0, Yaw, 0), Trace(InTrace)
		{
			// Away from the origin and turned, so that a mix-up between body and world directions shows.
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Facing);
			Run(Wait);
		}

		FVector Direction(double Degrees) const { return FRotator(0, Facing.Yaw + Degrees, 0).Vector(); }
		FVector Velocity() const { return Athlete->CentreOfMassVelocity() * SimUnits::MPerCm * FVector(1, 1, 0); }
		FVector Place() const { return Athlete->CentreOfMass() * SimUnits::MPerCm * FVector(1, 1, 0); }
		void Go(double Degrees, double Effort = 1) { Athlete->Intent.Move = Direction(Degrees) * Effort; }

		double SoleHeight(int32 Side) const
		{
			const FTransform Foot = Athlete->GetPart(AthleteParts::Feet[Side])->GetComponentTransform();
			const FVector Half = Segments()[AthleteParts::Feet[Side]].Size * 0.5;
			const FQuat Turn = Foot.GetRotation();
			return Foot.GetLocation().Z * SimUnits::MPerCm - FMath::Abs(Turn.GetAxisX().Z) * Half.X - FMath::Abs(Turn.GetAxisY().Z) * Half.Y - FMath::Abs(Turn.GetAxisZ().Z) * Half.Z;
		}

		void Note()
		{
			const double Dt = 1.0 / Rate;
			Noted += Dt;
			SpeedSum += Velocity().Size() * Dt;
			const double Weight = Athlete->MassKg * SimUnits::GravityMps2;
			Help += (Athlete->HelpForceN().Size() / Weight + Athlete->HelpTorqueNm().Size() / Weight) * Dt;
			Lean += FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Athlete->GetPart(Chest)->GetUpVector().Z, -1.0, 1.0))) * Dt;
			const double Height = Athlete->CentreOfMass().Z * SimUnits::MPerCm;
			Low = FMath::Min(Low, Height);
			High = FMath::Max(High, Height);
			bool bAnyDown = false;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const bool bDown = SoleHeight(Side) < 0.01;
				bAnyDown |= bDown;
				if (bDown)
				{
					// The slowest point of a rolling foot is the one touching the ground, so test both ends.
					const UPrimitiveComponent* Foot = Athlete->GetPart(AthleteParts::Feet[Side]);
					const FVector Ends[2] = {Foot->GetComponentLocation() + Foot->GetForwardVector() * 13 - Foot->GetUpVector() * 4, Foot->GetComponentLocation() - Foot->GetForwardVector() * 13 - Foot->GetUpVector() * 4};
					Skate += FMath::Min(Foot->GetPhysicsLinearVelocityAtPoint(Ends[0]).Size2D(), Foot->GetPhysicsLinearVelocityAtPoint(Ends[1]).Size2D()) * SimUnits::MPerCm * Dt;
					SkateTime += Dt;
				}
				Contacts += bDown && !bDownBefore[Side];
				bDownBefore[Side] = bDown;
				Knee = FMath::Max(Knee, Athlete->BendDeg(AthleteParts::Shanks[Side]));
			}
			Air += bAnyDown ? 0 : Dt;
		}

		void Record()
		{
			FString Line = FString::Printf(TEXT("%.4f,%d"), Clock, Athlete->IsUp());
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FTransform Part = Athlete->GetPart(static_cast<ESegment>(Index))->GetComponentTransform();
				const FVector P = Part.GetLocation() * SimUnits::MPerCm;
				const FQuat Q = Part.GetRotation();
				Line += FString::Printf(TEXT(",%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f"), P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W);
			}
			Trace->Add(Line);
		}

		void Run(double Seconds, TFunctionRef<void()> Each = [] {})
		{
			for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * Rate); ++Frame)
			{
				Field.World->Tick(LEVELTICK_All, 1.f / Rate);
				++GFrameCounter;
				Clock += 1.0 / Rate;
				if (bNoting && Athlete->IsUp())
				{
					Note();
				}
				if (Trace)
				{
					Record();
				}
				Each();
			}
		}
	};

	/** The start of every drill differs a little, because one lucky start proves little. */
	struct FStart { float Yaw; float Wait; };
	const FStart Starts[] = {{0, 1.f}, {130, 1.3f}, {-75, 1.65f}, {200, 2.1f}};

	void Say(const FString& Line)
	{
		UE_LOG(LogTemp, Display, TEXT("MEASURE %s"), *Line);
	}

	FString Join(const TArray<FString>& Results)
	{
		return FString::Join(Results, TEXT(" | "));
	}

	/** Runs straight, then does something, then has a while to show that it is still in control. */
	void Straight(FDrill& Drill, double Effort, double Seconds, FString& Out)
	{
		Drill.Go(0, Effort);
		double To4 = -1;
		const double Begin = Drill.Clock;
		const FVector From = Drill.Place();
		auto Watch = [&] { if (To4 < 0 && (Drill.Velocity() | Drill.Direction(0)) > 4) { To4 = Drill.Clock - Begin; } };
		Drill.Run(Seconds - 2, Watch);
		Drill.bNoting = true;
		Drill.Run(2, Watch);
		const FVector Way = Drill.Place() - From;
		const double Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Way.GetSafeNormal() | Drill.Direction(0), -1.0, 1.0)));
		const double T = FMath::Max(Drill.Noted, 0.001);
		Out = Drill.Athlete->IsUp()
			? FString::Printf(TEXT("%.1f m/s, 4 m/s after %.1f s, %.0f deg off, %.1f steps/s, skates %.2f m/s, airborne %.0f%%, lean %.0f deg, bobs %.0f cm, knee %.0f deg, help %.2f"),
				Drill.SpeedSum / T, To4, Off, Drill.Contacts / T, Drill.Skate / FMath::Max(Drill.SkateTime, 0.001), 100 * Drill.Air / T, Drill.Lean / T, (Drill.High - Drill.Low) * 100, Drill.Knee, Drill.Help / T)
			: FString(TEXT("FELL"));
	}

	/** What a person at the keyboard does: change their mind all the time. Seconds until the fall, or -1. */
	double Weave(float Rate, int32 Seed)
	{
		FRandomStream Random(Seed);
		FDrill Drill(Rate, Random.FRandRange(-180.f, 180.f), 1.f);
		while (Drill.Clock < 11 && Drill.Athlete->IsUp())
		{
			Drill.Go(Random.FRandRange(-90.f, 90.f), Random.FRand() < 0.15f ? 0 : 1);
			Drill.Run(Random.FRandRange(0.3f, 1.2f));
		}
		return Drill.Athlete->IsUp() ? -1 : Drill.Clock - 1;
	}

	void MeasureWeave(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60.f;
		const int32 First = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
		const int32 Tries = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 40;
		int32 Fell = 0;
		double Seconds = 0;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			const double Until = Weave(Rate, First + Try);
			Fell += Until > 0;
			Seconds += Until > 0 ? Until : 10;
		}
		Say(FString::Printf(TEXT("%.0f fps, %d weaves of 10 s: fell in %d, once every %.0f s"), Rate, Tries, Fell, Seconds / FMath::Max(1, Fell)));
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	/** The same with the pads all the way down. */
	void MeasureLow(float Rate, int32& LowFell, int32& LowTotal)
	{
		for (const double Turn : {0.0, 90.0, -90.0, 180.0})
		{
			TArray<FString> Results;
			for (const FStart& Start : Starts)
			{
				FDrill Drill(Rate, Start.Yaw, Start.Wait);
				Drill.Athlete->Intent.PadLevel = 1;
				Drill.Go(0);
				Drill.Run(1.5);
				double Hips = 0;
				Drill.Run(1, [&] { Hips += Drill.Athlete->GetPart(Pelvis)->GetComponentLocation().Z / Rate; });
				const double Before = Drill.Velocity().Size();
				Drill.Go(Turn);
				Drill.Run(3);
				LowFell += !Drill.Athlete->IsUp();
				++LowTotal;
				Results.Add(Drill.Athlete->IsUp() ? FString::Printf(TEXT("%.1f m/s, hips %.0f"), Before, Hips) : FString(TEXT("FELL")));
			}
			Say(FString::Printf(TEXT("%.0f fps low, cut %.0f deg: %s"), Rate, Turn, *Join(Results)));
		}
	}

	void MeasureRun(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60.f;
		int32 Fell = 0;
		int32 Total = 0;
		int32 LowFell = 0;
		int32 LowTotal = 0;
		if (Args.Contains(TEXT("low")))
		{
			MeasureLow(Rate, LowFell, LowTotal);
			Say(FString::Printf(TEXT("%.0f fps TOTAL low %d of %d"), Rate, LowFell, LowTotal));
			if (Args.Last() == TEXT("quit"))
			{
				FPlatformMisc::RequestExit(true);
			}
			return;
		}
		auto Tally = [&](const FDrill& Drill) { ++Total; Fell += !Drill.Athlete->IsUp(); return Drill.Athlete->IsUp(); };

		for (const double Effort : {1.0, 0.5})
		{
			for (const FStart& Start : Starts)
			{
				FDrill Drill(Rate, Start.Yaw, Start.Wait);
				FString Out;
				Straight(Drill, Effort, 6, Out);
				Tally(Drill);
				Say(FString::Printf(TEXT("%.0f fps effort %.1f: %s"), Rate, Effort, *Out));
			}
		}
		for (const double Turn : {45.0, -45.0, 90.0, -90.0, 180.0})
		{
			TArray<FString> Results;
			for (const FStart& Start : Starts)
			{
				FDrill Drill(Rate, Start.Yaw, Start.Wait);
				Drill.Go(0);
				Drill.Run(2.5);
				const double Before = Drill.Velocity().Size();
				Drill.Go(Turn);
				const double Begin = Drill.Clock;
				double Turned = -1;
				Drill.Run(3, [&] { if (Turned < 0 && Drill.Velocity().Size() > 2 && (Drill.Velocity().GetSafeNormal() | Drill.Direction(Turn)) > 0.94) { Turned = Drill.Clock - Begin; } });
				Results.Add(Tally(Drill) ? FString::Printf(TEXT("%.1f m/s, turned in %.1f s"), Before, Turned) : FString(TEXT("FELL")));
			}
			Say(FString::Printf(TEXT("%.0f fps cut %.0f deg: %s"), Rate, Turn, *Join(Results)));
		}
		{
			TArray<FString> Results;
			for (const FStart& Start : Starts)
			{
				FDrill Drill(Rate, Start.Yaw, Start.Wait);
				Drill.Go(0);
				Drill.Run(2.5);
				Drill.Go(0, 0);
				const FVector From = Drill.Place();
				double Distance = -1;
				Drill.Run(4, [&] { if (Distance < 0 && Drill.Velocity().Size() < 0.4) { Distance = FVector::Dist(From, Drill.Place()); } });
				Results.Add(Tally(Drill) ? FString::Printf(TEXT("%.1f m"), Distance) : FString(TEXT("FELL")));
			}
			Say(FString::Printf(TEXT("%.0f fps stop: %s"), Rate, *Join(Results)));
		}
		{
			TArray<FString> Results;
			for (int32 Seed = 1; Seed <= 8; ++Seed)
			{
				const double Until = Weave(Rate, Seed);
				++Total;
				Fell += Until > 0;
				Results.Add(Until < 0 ? FString(TEXT("up")) : FString::Printf(TEXT("FELL after %.1f s"), Until));
			}
			Say(FString::Printf(TEXT("%.0f fps weave 10 s: %s"), Rate, *Join(Results)));
		}
		MeasureLow(Rate, LowFell, LowTotal);
		for (const float ImpulseNs : {40.f, 80.f, 120.f, 250.f})
		{
			TArray<FString> Results;
			for (const double Side : {0.0, 90.0, 180.0, -90.0})
			{
				FString Two;
				for (int32 Try = 0; Try < 2; ++Try)
				{
					FDrill Drill(Rate, Starts[Try].Yaw, Starts[Try].Wait);
					Drill.Go(0);
					Drill.Run(2.5);
					Drill.Athlete->Shove(Drill.Direction(Side), ImpulseNs);
					Drill.Run(2.5);
					const bool bUp = Drill.Athlete->IsUp();
					if (ImpulseNs < 200)
					{
						Tally(Drill);
					}
					Two += bUp ? TEXT(" up") : TEXT(" FELL");
				}
				Results.Add(FString::Printf(TEXT("%.0f deg%s"), Side, *Two));
			}
			Say(FString::Printf(TEXT("%.0f fps hit %.0f Ns while running: %s"), Rate, ImpulseNs, *Join(Results)));
		}
		Say(FString::Printf(TEXT("%.0f fps TOTAL fell %d of %d (250 Ns hits not counted), low %d of %d"), Rate, Fell, Total, LowFell, LowTotal));
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	/** Writes where every body part is, 16 parts of position and rotation per line, for drawing outside Unreal. */
	void TraceRun(const TArray<FString>& Args)
	{
		if (Args.Num() < 2)
		{
			UE_LOG(LogTemp, Display, TEXT("lev.TraceRun <run|jog|cut|stop|back|weave|hit> <file> [frames per second] [quit]"));
			return;
		}
		const FString& What = Args[0];
		const float Rate = Args.Num() > 2 && Args[2].IsNumeric() ? FCString::Atof(*Args[2]) : 60.f;
		TArray<FString> Lines;
		{
			FDrill Drill(Rate, 0, 1.f, &Lines);
			Drill.Go(0, What == TEXT("jog") ? 0.5 : 1);
			Drill.Run(2.5);
			if (What == TEXT("cut")) { Drill.Go(70); }
			if (What == TEXT("stop")) { Drill.Go(0, 0); }
			if (What == TEXT("back")) { Drill.Go(180); }
			if (What == TEXT("hit")) { Drill.Athlete->Shove(Drill.Direction(90), 120); }
			if (What == TEXT("weave"))
			{
				for (const double Turn : {60.0, -50.0, 80.0, -80.0, 0.0})
				{
					Drill.Go(Turn);
					Drill.Run(0.7);
				}
			}
			Drill.Run(2.5);
		}
		const FString File = ToolFile(Args[1]);
		const bool bSaved = FFileHelper::SaveStringArrayToFile(Lines, *File);
		Say(FString::Printf(TEXT("%s %d frames to %s"), bSaved ? TEXT("wrote") : TEXT("could NOT write"), Lines.Num(), *File));
		if (Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand MeasureCommand(TEXT("lev.MeasureRun"), TEXT("lev.MeasureRun <frames per second> [low] [quit]: puts the jointed athlete through running drills, or only those with the pads down, and logs how it does."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureRun));
	FAutoConsoleCommand WeaveCommand(TEXT("lev.MeasureWeave"), TEXT("lev.MeasureWeave <frames per second> <first seed> <tries> [quit]: how long it stays up while changing direction all the time."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureWeave));
	FAutoConsoleCommand TraceCommand(TEXT("lev.TraceRun"), TEXT("Records a drill to a file."), FConsoleCommandWithArgsDelegate::CreateStatic(&TraceRun));
}

#endif
