// Takes pictures of an athlete without opening a window, to judge how it looks.
#include "Athlete.h"
#include "Football.h"
#include "LabField.h"
#include "SimUnits.h"
#include "OffscreenCamera.h"
#include "TestField.h"
#include "Components/SphereComponent.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"
#include "ToolFile.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

using namespace BodyPlan;

namespace
{
	/** How to bend one joint, in degrees. */
	struct FBend { ESegment Part; double Bend; double Side = 0; double Turn = 0; };

	struct FShot
	{
		const TCHAR* Name;
		FVector Eye;    // metres from the spot between the feet
		FVector Target;
		float Fov;
		TArray<FBend> Pose;
		double Pitch = 0; // of the pelvis
		double Drop = 0;  // of the pelvis, metres
		float Fall = 0; // seconds after a shove that knocks it over, with real physics
		bool bBall = false;
	};

	const TArray<FBend> Relaxed = {{UpperArmL, -4, -9}, {UpperArmR, -4, 9}, {ForearmL, -22}, {ForearmR, -22}, {ThighL, 0, -4}, {ThighR, 0, 4}, {FootL, 0, 4}, {FootR, 0, -4}};
	const TArray<FBend> Ready = {{Abdomen, 22}, {Chest, 12}, {Head, -30}, {UpperArmL, -35, -18}, {UpperArmR, -35, 18}, {ForearmL, -70}, {ForearmR, -70}, {ThighL, -78, -14}, {ThighR, -78, 14}, {ShankL, 92}, {ShankR, 92}, {FootL, -32, 8}, {FootR, -32, -8}};
	const TArray<FBend> Squat = {{Abdomen, 25}, {Chest, 10}, {Head, -25}, {UpperArmL, -85, -10}, {UpperArmR, -85, 10}, {ForearmL, -15}, {ForearmR, -15}, {ThighL, -110, -16}, {ThighR, -110, 16}, {ShankL, 130}, {ShankR, 130}, {FootL, -34, 6}, {FootR, -34, -6}};
	const TArray<FBend> Reach = {{Head, -10}, {UpperArmL, -95, -8}, {UpperArmR, -165, 12}, {ForearmL, -8}, {ForearmR, -20}};
	const TArray<FBend> Sprint = {{Abdomen, 8}, {Chest, 4}, {Head, -10}, {UpperArmL, -50, -8}, {UpperArmR, 45, 14}, {ForearmL, -95}, {ForearmR, -90}, {ThighL, 12}, {ThighR, -75}, {ShankL, 25}, {ShankR, 85}, {FootL, 30}, {FootR, -10}};
	const TArray<FBend> Wide = {{UpperArmL, 0, -88}, {UpperArmR, 0, 88}, {ForearmL, -90}, {ForearmR, -5}, {ThighL, 0, -25}, {ThighR, 0, 25}, {FootL, 0, 15}, {FootR, 0, -15}, {Head, 0, 0, 45}};

	const FShot Shots[] = {
		{TEXT("front"), {4.4, 0, 1.15}, {0, 0, 0.95}, 27, Relaxed},
		{TEXT("side"), {0, 4.4, 1.15}, {0, 0, 0.95}, 27, Relaxed},
		{TEXT("back"), {-4.4, 0, 1.15}, {0, 0, 0.95}, 27, Relaxed},
		{TEXT("threequarter"), {3.3, 2.7, 1.35}, {0, 0, 0.95}, 27, Relaxed},
		{TEXT("head"), {1.25, 0.75, 1.78}, {0.02, 0, 1.68}, 27, Relaxed},
		{TEXT("chest"), {1.9, -1.1, 1.6}, {0, 0, 1.36}, 27, Relaxed},
		{TEXT("hand"), {0.7, 1.4, 1.05}, {0.05, 0.27, 0.95}, 24, Relaxed},
		{TEXT("feet"), {1.0, 1.2, 0.5}, {0.03, 0, 0.18}, 28, Relaxed},
		{TEXT("ready"), {3.0, 2.8, 1.2}, {0.1, 0, 0.75}, 27, Ready, 18, 0.30},
		{TEXT("readyback"), {-3.0, 2.8, 1.5}, {0.1, 0, 0.75}, 27, Ready, 18, 0.30},
		{TEXT("squat"), {2.2, 3.6, 1.0}, {0.1, 0, 0.65}, 27, Squat, 12, 0.52},
		{TEXT("reach"), {3.1, 3.0, 1.4}, {0.1, 0, 1.15}, 30, Reach},
		{TEXT("sprint"), {1.8, 3.9, 1.2}, {0.05, 0, 0.95}, 27, Sprint, 10, 0.02},
		{TEXT("wide"), {4.4, -1.2, 1.3}, {0, 0, 1.0}, 30, Wide},
		{TEXT("action"), {3.4, 3.0, 1.3}, {0, 0, 0.6}, 30, {}, 0, 0, 0.9f},
		{TEXT("fallen"), {2.6, 2.6, 1.5}, {0, 0, 0.25}, 36, {}, 0, 0, 2.5f},
		{TEXT("far"), {14, 9, 4}, {0, 0, 1}, 40, Relaxed},
		{TEXT("ball"), {0.42, 0.36, 0.42}, {0, 0, 0.11}, 40, {}, 0, 0, 0, true},
	};

	/** Puts the parts where the joints say, for a picture. Only here: in the game nothing but physics moves them. */
	void Strike(AAthlete* Athlete, const FShot& Shot)
	{
		const TConstArrayView<FSegmentPlan> Plan = Segments();
		FTransform Places[Count];
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FQuat Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(Index == Pelvis ? Shot.Pitch : 0));
			for (const FBend& Bend : Shot.Pose)
			{
				if (Bend.Part == Index)
				{
					Turn = FQuat(FVector::RightVector, FMath::DegreesToRadians(Bend.Bend)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Bend.Side)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(Bend.Turn));
				}
			}
			if (Index == Pelvis)
			{
				Places[Index] = FTransform(Turn, (Plan[Index].Centre - FVector(0, 0, Shot.Drop)) * SimUnits::CmPerM);
				continue;
			}
			const FTransform& Parent = Places[Plan[Index].Parent];
			const FQuat World = Parent.GetRotation() * Turn;
			const FVector Joint = Parent.TransformPosition((Plan[Index].Joint - Plan[Plan[Index].Parent].Centre) * SimUnits::CmPerM);
			Places[Index] = FTransform(World, Joint + World.RotateVector((Plan[Index].Centre - Plan[Index].Joint) * SimUnits::CmPerM));
		}
		// Stand on the lowest sole.
		double Low = MAX_dbl;
		for (const ESegment Foot : {FootL, FootR})
		{
			for (const double X : {-0.14, 0.14}) { Low = FMath::Min(Low, Places[Foot].TransformPosition(FVector(X, 0, -0.04) * 100).Z); }
		}
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UPrimitiveComponent* Part = Athlete->GetPart(static_cast<ESegment>(Index));
			Part->SetSimulatePhysics(false);
			Part->SetWorldTransform(Places[Index] * FTransform(FVector(0, 0, -Low)));
		}
		Athlete->SetActorTickEnabled(false);
	}

	/** One picture after another, a frame at a time, so that shaders and light have time to settle. */
	struct FStudio
	{
		FString Path;
		TArray<const FShot*> Queue;
		TUniquePtr<FTestField> Field;
		TUniquePtr<FOffscreenCamera> Camera;
		int32 Frame = 0;
		int32 Current = 0;
		bool bQuit = false;

		void Open()
		{
			Field = MakeUnique<FTestField>();
			Camera = MakeUnique<FOffscreenCamera>(Field->World, 1100, 1100);
			LabField::Build(Field->World, 200.f);

			const FShot& Shot = *Queue[Current];
			Camera->Aim(Shot.Eye * 100, Shot.Target * 100, Shot.Fov);
			if (Shot.bBall)
			{
				AFootball* Ball = Field->World->SpawnActor<AFootball>(FVector(0, 0, 11), FRotator(8, 25, 20));
				Ball->GetBody()->SetSimulatePhysics(false);
				return;
			}
			const double Began = FPlatformTime::Seconds();
			AAthlete* Athlete = Field->World->SpawnActor<AAthlete>(FVector(0, 0, 102.5), FRotator::ZeroRotator);
			UE_LOG(LogTemp, Display, TEXT("PORTRAIT spawned in %.1f ms"), (FPlatformTime::Seconds() - Began) * 1000);
			if (Shot.Fall > 0)
			{
				Field->Step(1);
				Athlete->Shove(FVector(-0.4, 1, 0), 420);
				Field->Step(Shot.Fall);
				FVector Middle = Athlete->GetPart(Pelvis)->GetComponentLocation();
				Middle.Z = 0;
				Camera->Actor->AddActorWorldOffset(Middle);
			}
			else
			{
				Strike(Athlete, Shot);
			}
		}

		bool Tick(float)
		{
			if (!Field)
			{
				Open();
				Frame = 0;
			}
			if (Frame == 0)
			{
				FOffscreenCamera::LightSky(Field->World);
			}
			const FShot& Shot = *Queue[Current];
			// Time stands still for a pose; physics carries on slowly for an action.
			Field->World->Tick(LEVELTICK_All, Shot.Fall > 0 ? 0.0002f : 1.f / 60.f);
			Camera->Draw(Field->World);
			Frame = FOffscreenCamera::IsBusy() ? 0 : Frame + 1;
			if (Frame < 40)
			{
				return true;
			}
			const FString File = FString::Printf(TEXT("%s_%s.png"), *Path, Shot.Name);
			const bool bSaved = Camera->Save(File);
			UE_LOG(LogTemp, Display, TEXT("PORTRAIT %s %s"), bSaved ? TEXT("saved") : TEXT("COULD NOT SAVE"), *File);
			Camera.Reset();
			Field.Reset();
			if (++Current < Queue.Num())
			{
				return true;
			}
			if (bQuit)
			{
				FPlatformMisc::RequestExit(false);
			}
			delete this;
			return false;
		}
	};

	void Portrait(const TArray<FString>& Args)
	{
		if (Args.Num() == 0 || !FApp::CanEverRender())
		{
			UE_LOG(LogTemp, Display, TEXT("PORTRAIT needs a file to save to and an editor that draws"));
			return;
		}
		FStudio* Studio = new FStudio;
		Studio->Path = FPaths::GetBaseFilename(ToolFile(Args[0]), false);
		for (int32 Index = 1; Index < Args.Num(); ++Index)
		{
			Studio->bQuit |= Args[Index] == TEXT("quit");
			for (const FShot& Shot : Shots)
			{
				if (Args[Index] == Shot.Name || Args[Index] == TEXT("all"))
				{
					Studio->Queue.Add(&Shot);
				}
			}
		}
		if (Studio->Queue.Num() == 0)
		{
			Studio->Queue.Add(&Shots[0]);
		}
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(Studio, &FStudio::Tick));
	}

	FAutoConsoleCommand PortraitCommand(TEXT("lev.Portrait"), TEXT("lev.Portrait <file.png> [front side back threequarter head chest hand feet ready readyback squat reach sprint wide action fallen far ball | all] [quit]: saves a picture of each."), FConsoleCommandWithArgsDelegate::CreateStatic(&Portrait));
}

#endif
