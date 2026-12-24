#include "PairField.h"
#include "SimUnits.h"
#include "ToolFile.h"
#include "Misc/FileHelper.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace BodyPlan;

namespace
{
	FString Place(const UPrimitiveComponent* Part)
	{
		const FVector P = Part->GetComponentLocation() * SimUnits::MPerCm;
		const FQuat Q = Part->GetComponentQuat();
		return FString::Printf(TEXT(",%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f"), P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W);
	}

	/** Records two athletes in the same line format as lev.TraceRun: <file>_tackler.csv, <file>_runner.csv, and <file>_ball.csv with one part per line. */
	void TraceArms(const TArray<FString>& Args)
	{
		if (Args.Num() < 2)
		{
			UE_LOG(LogTemp, Display, TEXT("lev.TraceArms <wrap|low|far|fall|away|charge|stiff|meet|shove|hit|drop> <file without extension> [frames per second] [runner turned by degrees] [Ns that throw the tackler in] [quit]"));
			return;
		}
		const FString& What = Args[0];
		auto Is = [&What](const TCHAR* Name) { return What == Name; };
		const float Rate = Args.Num() > 2 && Args[2].IsNumeric() ? FMath::Max(5.f, FCString::Atof(*Args[2])) : 60;
		const float Turn = Args.Num() > 3 && Args[3].IsNumeric() ? FCString::Atof(*Args[3]) : 0;
		const float Ns = Args.Num() > 4 && Args[4].IsNumeric() ? FCString::Atof(*Args[4]) : 200;
		TArray<FString> Lines[3];
		{
			FPairField Pair(Is(TEXT("far")) ? 1.3 : Is(TEXT("shove")) || Is(TEXT("drop")) ? 4 : Is(TEXT("charge")) || Is(TEXT("meet")) || Is(TEXT("hit")) ? 1.1 : Is(TEXT("stiff")) ? 1.3 : 0.65, 0, Rate, Turn);
			Pair.Each = [&]
			{
				for (int32 Who = 0; Who < 2; ++Who)
				{
					const AAthlete* Athlete = Who ? Pair.Runner : Pair.Tackler;
					FString Line = FString::Printf(TEXT("%.4f,%d"), Pair.Clock, Athlete->IsUp());
					for (int32 Index = 0; Index < Count; ++Index)
					{
						Line += Place(Athlete->GetPart(static_cast<ESegment>(Index)));
					}
					Lines[Who].Add(Line);
				}
				if (Pair.Ball)
				{
					Lines[2].Add(FString::Printf(TEXT("%.4f,%d"), Pair.Clock, Pair.Ball->IsHeld()) + Place(Pair.Ball->GetBody()));
				}
			};
			if (Is(TEXT("charge")) || Is(TEXT("stiff")) || Is(TEXT("meet")) || Is(TEXT("shove")) || Is(TEXT("hit")) || Is(TEXT("drop")))
			{
				Pair.HandBall();
			}
			Pair.Run(0.7);
			Pair.Runner->Intent.bStiffArm = Is(TEXT("stiff"));
			Pair.Run(0.3);
			FPlayerIntent& Intent = Pair.Tackler->Intent;
			Intent.bWrap = !(Is(TEXT("meet")) || Is(TEXT("shove")) || Is(TEXT("hit")) || Is(TEXT("drop")));
			Intent.PadLevel = Is(TEXT("low")) ? 1 : 0;
			if (Is(TEXT("charge")) || Is(TEXT("stiff"))) { Pair.Tackler->Shove(Pair.Direction(0), Ns); }
			if (Is(TEXT("meet"))) { Pair.Tackler->Shove(Pair.Direction(0), 80); }
			if (Is(TEXT("hit"))) { Pair.Tackler->Shove(Pair.Direction(0), 400); }
			if (Is(TEXT("shove"))) { Pair.Runner->Shove(Pair.Direction(90), 60); }
			if (Is(TEXT("drop"))) { Pair.Runner->Shove(Pair.Direction(180), 250); }
			int32 Before = 0;
			auto Say = [&]
			{
				const int32 Now = Pair.Tackler->HandsHolding();
				if (Now != Before)
				{
					UE_LOG(LogTemp, Display, TEXT("MEASURE %.2f s: %d hands holding"), Pair.Clock, Now);
				}
				Before = Now;
			};
			Pair.Run(1, Say);
			if (Is(TEXT("fall"))) { Pair.Tackler->Shove(Pair.Direction(180), 250); }
			if (Is(TEXT("away"))) { Pair.Runner->Shove(Pair.Direction(0), 200); }
			Pair.Run(3, Say);
		}
		const TCHAR* Names[] = {TEXT("tackler"), TEXT("runner"), TEXT("ball")};
		for (int32 Who = 0; Who < 3; ++Who)
		{
			const FString File = FString::Printf(TEXT("%s_%s.csv"), *ToolFile(Args[1]), Names[Who]);
			const bool bSaved = FFileHelper::SaveStringArrayToFile(Lines[Who], *File);
			UE_LOG(LogTemp, Display, TEXT("ARMS %s %s"), bSaved ? TEXT("wrote") : TEXT("could NOT write"), *File);
		}
		if (Args.Last() == TEXT("quit"))
		{
			FPlatformMisc::RequestExit(true);
		}
	}

	FAutoConsoleCommand TraceArmsCommand(TEXT("lev.TraceArms"), TEXT("Records two athletes in a drill for the arms to files."), FConsoleCommandWithArgsDelegate::CreateStatic(&TraceArms));
}

#endif
