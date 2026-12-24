// Films a try of the blocking drill in which the computer plays both sides, without opening a window.
#include "Athlete.h"
#include "BlockReferee.h"
#include "ChaseCamera.h"
#include "LabField.h"
#include "OffscreenCamera.h"
#include "TestField.h"
#include "ToolFile.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace
{
	struct FBlockFilm
	{
		FString Path;
		int32 Seed = 1;
		int32 Try = 0;
		float From = 0;   // seconds after the start of the try
		int32 Pictures = 24;
		float Gap = 0.1f; // seconds between pictures
		bool bChase = false;
		bool bQuit = false;

		TUniquePtr<FTestField> Field;
		TUniquePtr<FOffscreenCamera> Camera;
		ABlockReferee* Referee = nullptr;
		AChaseCamera* Chase = nullptr;
		int32 Settled = 0;
		int32 Taken = 0;
		float Live = 0;

		FBlockFilm() = default;

		void Open()
		{
			Field = MakeUnique<FTestField>();
			Camera = MakeUnique<FOffscreenCamera>(Field->World, 1280, 720);
			LabField::Build(Field->World);
			ABlockReferee::PaintLane(Field->World);
			Referee = Field->World->SpawnActor<ABlockReferee>();
			Chase = Field->World->SpawnActor<AChaseCamera>();
			Referee->StartMatch(Seed);
			while ((Referee->GetMatch().TriesPlayed() < Try || Referee->GetPhase() != ABlockReferee::EPhase::Live) && Referee->GetPhase() != ABlockReferee::EPhase::Final)
			{
				Field->Step(1.f / 60);
			}
			while (Live < From - 0.5f)
			{
				Field->Step(1.f / 60);
				Live += 1.f / 60;
			}
		}

		void Aim()
		{
			const AAthlete* Blocker = Referee->GetPlayer(Referee->GetBlockerSide());
			const AAthlete* Rusher = Referee->GetPlayer(1 - Referee->GetBlockerSide());
			if (bChase)
			{
				Chase->Follow(Blocker, Rusher, true);
				Camera->Aim(Chase->GetActorLocation(), Chase->GetActorLocation() + Chase->GetActorForwardVector() * 100, Chase->GetCameraComponent()->FieldOfView);
				return;
			}
			FVector Middle = (Blocker->CentreOfMass() + Rusher->CentreOfMass()) * 0.5;
			Middle.Z = 85;
			Camera->Aim(Middle + FVector(-120, -440, 70), Middle, 42);
		}

		bool Tick(float)
		{
			if (!Field)
			{
				Open();
				FOffscreenCamera::LightSky(Field->World);
			}
			// Hold still until the shaders are ready and the picture has settled.
			if (Settled < 30)
			{
				Aim();
				Field->World->Tick(LEVELTICK_All, 0.0001f);
				Camera->Draw(Field->World);
				Settled = FOffscreenCamera::IsBusy() ? 0 : Settled + 1;
				return true;
			}
			Field->Step(1.f / 60);
			Live += 1.f / 60;
			Aim();
			Camera->Draw(Field->World);
			if (Live >= From + Taken * Gap)
			{
				Camera->Save(FString::Printf(TEXT("%s_%03d.png"), *Path, Taken));
				UE_LOG(LogTemp, Display, TEXT("FILM %03d %.2f s: call %d"), Taken, Live, static_cast<int32>(Referee->GetRush().GetCall()));
				++Taken;
			}
			if (Taken < Pictures)
			{
				return true;
			}
			Camera.Reset();
			Field.Reset();
			if (bQuit)
			{
				FPlatformMisc::RequestExit(false);
			}
			delete this;
			return false;
		}
	};

	FAutoConsoleCommand FilmBlockCommand(TEXT("lev.FilmBlock"), TEXT("lev.FilmBlock <file without extension> <seed> <try, from 0> <from second> <pictures> <seconds between> [chase] [quit]: saves pictures of the computer playing the blocking drill against itself."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() < 6 || !FApp::CanEverRender())
		{
			UE_LOG(LogTemp, Display, TEXT("FILM needs six arguments and an editor that draws"));
			return;
		}
		FBlockFilm* Film = new FBlockFilm;
		Film->Path = ToolFile(Args[0]);
		Film->Seed = FCString::Atoi(*Args[1]);
		Film->Try = FCString::Atoi(*Args[2]);
		Film->From = FCString::Atof(*Args[3]);
		Film->Pictures = FCString::Atoi(*Args[4]);
		Film->Gap = FCString::Atof(*Args[5]);
		Film->bChase = Args.Contains(TEXT("chase"));
		Film->bQuit = Args.Contains(TEXT("quit"));
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(Film, &FBlockFilm::Tick));
	}));
}

#endif
