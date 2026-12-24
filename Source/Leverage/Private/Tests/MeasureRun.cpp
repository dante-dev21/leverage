#include "Athlete.h"
#include "AthleteParts.h"
#include "Football.h"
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
		double Sliding[2] = {0, 0};
		TArray<double> Slid; // how far a foot slid over the grass while it was down, one for each step, m

		FDrill(float InRate, float Yaw, float Wait, TArray<FString>* InTrace = nullptr) : Rate(InRate), Facing(0, Yaw, 0), Trace(InTrace)
		{
			// Away from the origin and turned, so that a mix-up between body and world directions shows.
			Athlete = Field.World->SpawnActor<AAthlete>(FVector(300, -200, 102.5), Facing);
			Run(Wait);
		}

		/** Under the right arm. */
		bool HandBall()
		{
			return Athlete->TakeBall(Field.World->SpawnActor<AFootball>(Athlete->GetActorLocation() + Athlete->GetActorRightVector() * 60, FRotator::ZeroRotator));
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
					const double Slip = FMath::Min(Foot->GetPhysicsLinearVelocityAtPoint(Ends[0]).Size2D(), Foot->GetPhysicsLinearVelocityAtPoint(Ends[1]).Size2D()) * SimUnits::MPerCm * Dt;
					Skate += Slip;
					Sliding[Side] += Slip;
					SkateTime += Dt;
				}
				Contacts += bDown && !bDownBefore[Side];
				if (!bDown && bDownBefore[Side])
				{
					Slid.Add(Sliding[Side]);
				}
				Sliding[Side] *= bDown;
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
		Out = !Drill.Athlete->HasFallen()
			? FString::Printf(TEXT("%.1f m/s, 4 m/s after %.1f s, %.0f deg off, %.1f steps/s, skates %.2f m/s, airborne %.0f%%, lean %.0f deg, bobs %.0f cm, knee %.0f deg, help %.2f"),
				Drill.SpeedSum / T, To4, Off, Drill.Contacts / T, Drill.Skate / FMath::Max(Drill.SkateTime, 0.001), 100 * Drill.Air / T, Drill.Lean / T, (Drill.High - Drill.Low) * 100, Drill.Knee, Drill.Help / T)
			: FString(TEXT("FELL"));
	}

	/** What a person at the keyboard does: change their mind all the time. Seconds until the fall, or -1. */
	double Weave(float Rate, int32 Seed)
	{
		FRandomStream Random(Seed);
		FDrill Drill(Rate, Random.FRandRange(-180.f, 180.f), 1.f);
		double Prev = 0;
		while (Drill.Clock < 11 && !Drill.Athlete->HasFallen())
		{
			const float Turn = Random.FRandRange(-90.f, 90.f); const bool bStop = Random.FRand() < 0.15f; // TEMP
			const FVector V = Drill.Velocity(); const double At = Drill.Clock;
			Drill.Go(Turn, bStop ? 0 : 1);
			double FellAt = -1; int32 PushedF = 0;
			Drill.Run(Random.FRandRange(0.3f, 1.2f), [&] { if (FellAt < 0) { PushedF += Drill.Athlete->PushForceN().Size() > 0; if (Drill.Athlete->HasFallen()) { FellAt = Drill.Clock - At; } } });
			if (FellAt >= 0) { const FVector D = Drill.Direction(Turn); UE_LOG(LogTemp, Display, TEXT("WEAVEFALL seed %d at %.1f s, %.2f s after key: %s, speed then %.1f, turn asked %.0f, before that %.0f, pushed %d frames"), Seed, Drill.Clock, FellAt, bStop ? TEXT("STOP") : TEXT("go"), V.Size(), bStop ? 0.0 : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(V.GetSafeNormal() | D, -1.0, 1.0))), Prev, PushedF); }
			Prev = bStop ? -1 : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(V.GetSafeNormal() | Drill.Direction(Turn), -1.0, 1.0)));
		}
		return !Drill.Athlete->HasFallen() ? -1 : Drill.Clock - 1;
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
				LowFell += Drill.Athlete->HasFallen();
				++LowTotal;
				Results.Add(!Drill.Athlete->HasFallen() ? FString::Printf(TEXT("%.1f m/s, hips %.0f"), Before, Hips) : FString(TEXT("FELL")));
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
		auto Tally = [&](const FDrill& Drill) { ++Total; Fell += Drill.Athlete->HasFallen(); return !Drill.Athlete->HasFallen(); };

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
					const bool bUp = !Drill.Athlete->HasFallen();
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

	/** From standing to full speed with the ball, straight ahead: how soon, how fast, and what the stride is like at that speed. */
	void MeasureDash(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60.f;
		const int32 Tries = Args.Num() > 1 && Args[1].IsNumeric() ? FCString::Atoi(*Args[1]) : 8;
		const bool bLow = Args.Contains(TEXT("low"));
		constexpr double TenYardsM = 9.144;
		double Most = 0, Kept = 0, Least = MAX_dbl, Tens = 0, Skate = 0, Help = 0, Lean = 0, Air = 0, Rhythm = 0, Down = 0;
		int32 Fell = 0;
		for (int32 Try = 0; Try < Tries; ++Try)
		{
			FDrill Drill(Rate, 130.f + Try * 360.f / Tries, 1.f + 0.13f * Try);
			Drill.HandBall();
			Drill.Run(0.3);
			Drill.Athlete->Intent.PadLevel = bLow;
			Drill.Go(0);
			const FVector From = Drill.Place();
			const double Begin = Drill.Clock;
			double To4 = -1, Ten = -1, Top = 0, Slowest = MAX_dbl;
			auto Watch = [&]
			{
				const double Speed = Drill.Velocity() | Drill.Direction(0);
				To4 = To4 < 0 && Speed > 4 ? Drill.Clock - Begin : To4;
				Ten = Ten < 0 && ((Drill.Place() - From) | Drill.Direction(0)) > TenYardsM ? Drill.Clock - Begin : Ten;
				Top = FMath::Max(Top, Speed);
				Slowest = Drill.bNoting ? FMath::Min(Slowest, Speed) : Slowest;
			};
			Drill.Run(3, Watch);
			Drill.bNoting = true;
			Drill.Run(3, Watch);
			if (Drill.Athlete->HasFallen())
			{
				++Fell;
				Say(FString::Printf(TEXT("%.0f fps dash: FELL, 9.1 m after %.2f s, fastest %.1f m/s"), Rate, Ten, Top));
				continue;
			}
			const double T = Drill.Noted;
			const double Speed = Drill.SpeedSum / T;
			const double Steps = FMath::Max(1, Drill.Contacts) / T;
			Say(FString::Printf(TEXT("%.0f fps dash: 4 m/s after %.2f s, 9.1 m after %.2f s, %.1f m/s (never under %.1f), %.1f steps/s of %.2f m, %.0f ms down and %.0f in the air, skates %.2f m/s, lean %.0f deg, bobs %.0f cm, knee %.0f deg, help %.2f"),
				Rate, To4, Ten, Speed, Slowest, Steps, Speed / Steps, 1000 * Drill.SkateTime / T / Steps, 1000 * Drill.Air / T / Steps, Drill.Skate / FMath::Max(Drill.SkateTime, 0.001), Drill.Lean / T, (Drill.High - Drill.Low) * 100, Drill.Knee, Drill.Help / T));
			Most = FMath::Max(Most, Top);
			Kept += Speed;
			Least = FMath::Min(Least, Slowest);
			Tens += Ten;
			Skate += Drill.Skate / FMath::Max(Drill.SkateTime, 0.001);
			Help += Drill.Help / T;
			Lean += Drill.Lean / T;
			Air += Drill.Air / T;
			Rhythm += Steps;
			Down += 1000 * Drill.SkateTime / T / Steps;
		}
		const double Of = FMath::Max(1, Tries - Fell);
		Say(FString::Printf(TEXT("%.0f fps DASH%s fell %d of %d, 9.1 m in %.2f s, %.2f m/s, fastest %.1f, never under %.1f, %.1f steps/s, down %.0f ms, air %.0f%%, skates %.2f, lean %.0f, help %.2f"),
			Rate, bLow ? TEXT(" low") : TEXT(""), Fell, Tries, Tens / Of, Kept / Of, Most, Fell < Tries ? Least : 0.0, Rhythm / Of, Down / Of, 100 * Air / Of, Skate / Of, Lean / Of, Help / Of));
		if (Args.Num() > 0 && Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	/** One number out of several starts: the middle one, and the fastest and slowest. Milliseconds. */
	FString Spread(TArray<double> Seconds, int32 Of)
	{
		if (Seconds.IsEmpty())
		{
			return TEXT("never");
		}
		Seconds.Sort();
		const FString Missing = Seconds.Num() < Of ? FString::Printf(TEXT(", %d never"), Of - Seconds.Num()) : FString();
		return FString::Printf(TEXT("%.0f (%.0f to %.0f%s)"), Seconds[Seconds.Num() / 2] * 1000, Seconds[0] * 1000, Seconds.Last() * 1000, *Missing);
	}

	/**
	 * How soon the body answers a key. The same run is done twice, once without the key, and the two are compared, so that the sway of the stride does not count.
	 * The key comes at eight different moments of the stride.
	 */
	void MeasureAnswer(const TArray<FString>& Args)
	{
		const float Rate = Args.Num() > 0 ? FMath::Max(5.f, FCString::Atof(*Args[0])) : 60.f;
		constexpr int32 Moments = 8;
		{
			FDrill WarmUp(Rate, 0, 0.5f); // the first world of a session runs a little differently
		}
		struct FKey { const TCHAR* Name; double Turn; double Effort; };
		const FKey Keys[] = {{TEXT("cut 45"), 45, 1}, {TEXT("cut 90"), 90, 1}, {TEXT("turn back"), 180, 1}, {TEXT("stop"), 0, 0}};
		TArray<double> Look[4], Moved[4], Half[4], Most[4], Turned[4], Fast[4];
		double Lent[4] = {0, 0, 0, 0}, Done[4] = {0, 0, 0, 0}, Pushed[4] = {0, 0, 0, 0}, MostPushed = 0, Air[4] = {0, 0, 0, 0}, Noted[4] = {0, 0, 0, 0}, Leant[4] = {0, 0, 0, 0};
		TArray<double> Slid[5];
		int32 Fell[4] = {0, 0, 0, 0};
		double Twist = 0, HeadSway = 0;
		for (int32 Moment = 0; Moment < Moments; ++Moment)
		{
			constexpr double After = 3;
			auto Yaw = [](const FDrill& Drill, ESegment Part) { return Drill.Athlete->GetPart(Part)->GetForwardVector().HeadingAngle(); };
			auto Begin = [&](FDrill& Drill) { Drill.Go(0); Drill.Run(2.5 + Moment * 0.045); };
			TArray<FVector> Without;
			TArray<double> HeadWithout;
			FVector Was;
			{
				FDrill Drill(Rate, 0, 1.f);
				Begin(Drill);
				Was = Drill.Velocity();
				double Left = 0, Right = 0, Down = MAX_dbl, Up = -MAX_dbl;
				Drill.Run(After, [&]
				{
					Without.Add(Drill.Velocity());
					HeadWithout.Add(Yaw(Drill, Head));
					const double Apart = FMath::FindDeltaAngleRadians(Yaw(Drill, Pelvis), Yaw(Drill, Chest));
					Left = FMath::Min(Left, Apart);
					Right = FMath::Max(Right, Apart);
					const double Nod = Drill.Athlete->GetPart(Head)->GetForwardVector().Z;
					Down = FMath::Min(Down, Nod);
					Up = FMath::Max(Up, Nod);
				});
				Twist += FMath::RadiansToDegrees(Right - Left) / Moments;
				HeadSway += FMath::RadiansToDegrees(Up - Down) / Moments;
			}
			for (int32 Key = 0; Key < UE_ARRAY_COUNT(Keys); ++Key)
			{
				FDrill Drill(Rate, 0, 1.f);
				Begin(Drill);
				Drill.Go(Keys[Key].Turn, Keys[Key].Effort);
				const FVector Change = Drill.Direction(Keys[Key].Turn) * Was.Size() * Keys[Key].Effort - Was;
				const FVector Way = Change.GetSafeNormal();
				FVector Before = Drill.Velocity();
				double At[6] = {-1, -1, -1, -1, -1, -1};
				int32 Frame = 0;
				// How the feet stay on the grass in the first second.
				Drill.bNoting = true;
				Drill.Run(After, [&]
				{
					MostPushed = FMath::Max(MostPushed, Drill.Athlete->PushForceN().Size());
					Drill.bNoting &= Frame < Rate;
					if (At[3] < 0 && Drill.Athlete->IsUp())
					{
						Pushed[Key] += (Drill.Athlete->PushForceN() | Way) / (Drill.Athlete->MassKg * Rate);
						Lent[Key] += (Drill.Athlete->HelpForceN() | Way) / (Drill.Athlete->MassKg * Rate);
						Done[Key] += (Drill.Velocity() | Way) - (Before | Way);
					}
					Before = Drill.Velocity();
					const double Clock = (Frame + 1) / Rate;
					auto Reached = [&](int32 What, bool bNow) { if (At[What] < 0 && bNow) { At[What] = Clock; } };
					Reached(0, FMath::Abs(FMath::FindDeltaAngleRadians(HeadWithout[Frame], Yaw(Drill, Head))) > FMath::DegreesToRadians(10.0));
					Reached(1, ((Drill.Velocity() - Without[Frame]) | Way) > 1);
					Reached(2, ((Drill.Velocity() - Was) | Way) > 0.5 * Change.Size());
					Reached(3, ((Drill.Velocity() - Was) | Way) > 0.9 * Change.Size());
					Reached(4, Drill.Velocity().Size() > 1 && (Drill.Velocity().GetSafeNormal() | Drill.Direction(Keys[Key].Turn)) > FMath::Cos(FMath::DegreesToRadians(20.0)));
					Reached(5, (Drill.Velocity() | Drill.Direction(Keys[Key].Turn)) > 4);
					++Frame;
				});
				Slid[Key].Append(Drill.Slid);
				Air[Key] += Drill.Air;
				Leant[Key] += Drill.Lean;
				Noted[Key] += Drill.Noted;
				Fell[Key] += Drill.Athlete->HasFallen();
				TArray<double>* Lists[6] = {&Look[Key], &Moved[Key], &Half[Key], &Most[Key], &Turned[Key], &Fast[Key]};
				for (int32 What = 0; What < 6; ++What)
				{
					if (At[What] >= 0)
					{
						Lists[What]->Add(At[What]);
					}
				}
			}
		}
		for (int32 Key = 0; Key < UE_ARRAY_COUNT(Keys); ++Key)
		{
			Say(FString::Printf(TEXT("%.0f fps %s: ms until the head turns %s, 1 m/s changed %s, half done %s, nearly done %s, fell %d of %d"), Rate, Keys[Key].Name,
				Keys[Key].Effort > 0 ? *Spread(Look[Key], Moments) : TEXT("-"), *Spread(Moved[Key], Moments), *Spread(Half[Key], Moments), *Spread(Most[Key], Moments), Fell[Key], Moments));
			if (Keys[Key].Effort > 0)
			{
				Say(FString::Printf(TEXT("%.0f fps %s: ms until he moves within 20 deg of the new way %s, at 4 m/s that way %s. %.0f%% of the change came from the help along the ground"), Rate, Keys[Key].Name,
					*Spread(Turned[Key], Moments), *Spread(Fast[Key], Moments), 100 * Lent[Key] / FMath::Max(0.1, Done[Key])));
			}
		}
		for (int32 Key = 0; Key < UE_ARRAY_COUNT(Keys); ++Key)
		{
			Slid[Key].Sort();
			const int32 Of = Slid[Key].Num();
			Say(FString::Printf(TEXT("%.0f fps %s, first second: a foot on the grass slides %.1f cm a step in the middle one, one in ten over %.1f cm, most %.1f cm (%d steps), in the air %.0f%%, chest leans %.0f deg, %.0f%% of the change came from lev.Push"), Rate, Keys[Key].Name,
				Of ? Slid[Key][Of / 2] * 100 : 0.0, Of ? Slid[Key][Of * 9 / 10] * 100 : 0.0, Of ? Slid[Key].Last() * 100 : 0.0, Of, 100 * Air[Key] / FMath::Max(0.01, Noted[Key]), Leant[Key] / FMath::Max(0.01, Noted[Key]), 100 * Pushed[Key] / FMath::Max(0.1, Done[Key])));
		}
		Say(FString::Printf(TEXT("%.0f fps lev.Push did at most %.0f N"), Rate, MostPushed));
		TArray<double> To[3];
		for (const FStart& Start : Starts)
		{
			FDrill Drill(Rate, Start.Yaw, Start.Wait);
			Drill.Go(0);
			const double From = Drill.Clock;
			double At[3] = {-1, -1, -1};
			const double Speeds[3] = {1, 2, 4};
			Drill.Run(3, [&] { for (int32 What = 0; What < 3; ++What) { if (At[What] < 0 && (Drill.Velocity() | Drill.Direction(0)) > Speeds[What]) { At[What] = Drill.Clock - From; To[What].Add(At[What]); } } });
		}
		Say(FString::Printf(TEXT("%.0f fps start: ms to 1 m/s %s, 2 m/s %s, 4 m/s %s"), Rate, *Spread(To[0], UE_ARRAY_COUNT(Starts)), *Spread(To[1], UE_ARRAY_COUNT(Starts)), *Spread(To[2], UE_ARRAY_COUNT(Starts))));
		TArray<double> Again;
		for (const FStart& Start : Starts)
		{
			// A stop counts as a hard turn, and must not make the next start careful.
			FDrill Drill(Rate, Start.Yaw, Start.Wait);
			Drill.Go(0);
			Drill.Run(2.5);
			Drill.Go(0, 0);
			Drill.Run(2);
			Drill.Go(0);
			const double From = Drill.Clock;
			double At = -1;
			Drill.Run(3, [&] { if (At < 0 && (Drill.Velocity() | Drill.Direction(0)) > 4) { At = Drill.Clock - From; Again.Add(At); } });
		}
		Say(FString::Printf(TEXT("%.0f fps start again 2 s after a stop at full speed: ms to 4 m/s %s"), Rate, *Spread(Again, UE_ARRAY_COUNT(Starts))));
		Say(FString::Printf(TEXT("%.0f fps looks: shoulders turn %.0f deg against the hips from side to side, head nods %.0f deg"), Rate, Twist, HeadSway));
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
			UE_LOG(LogTemp, Display, TEXT("lev.TraceRun <run|jog|cut|cut90|stop|back|weave|hit> <file> [frames per second] [quit]"));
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
			if (What == TEXT("cut90")) { Drill.Go(90); }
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
	FAutoConsoleCommand AnswerCommand(TEXT("lev.MeasureAnswer"), TEXT("lev.MeasureAnswer <frames per second> [quit]: how soon the body answers a key, and how loose it looks."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureAnswer));
	FAutoConsoleCommand DashCommand(TEXT("lev.MeasureDash"), TEXT("lev.MeasureDash <frames per second> [tries] [low] [quit]: straight ahead with the ball, from standing to full speed."), FConsoleCommandWithArgsDelegate::CreateStatic(&MeasureDash));
	FAutoConsoleCommand TraceCommand(TEXT("lev.TraceRun"), TEXT("Records a drill to a file."), FConsoleCommandWithArgsDelegate::CreateStatic(&TraceRun));
}

#endif
