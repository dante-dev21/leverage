// Films a carry of one on one in which the computer plays both sides, without opening a window.
#include "Athlete.h"
#include "ChaseCamera.h"
#include "LabField.h"
#include "OffscreenCamera.h"
#include "OneOnOneReferee.h"
#include "TestField.h"
#include "ToolFile.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace
{
	struct FFilm
	{
		FString Path;
		int32 Seed = 1;
		int32 Carry = 0;
		float From = 1;   // seconds after the start of the carry
		int32 Pictures = 24;
		float Gap = 0.1f; // seconds between pictures
		bool bChase = false;
		bool bDefend = false;
		bool bQuit = false;

		TUniquePtr<FTestField> Field;
		TUniquePtr<FOffscreenCamera> Camera;
		AOneOnOneReferee* Referee = nullptr;
		AChaseCamera* Chase = nullptr;
		int32 Settled = 0;
		int32 Taken = 0;
		float Live = 0;

		FFilm() = default;

		void Open()
		{
			Field = MakeUnique<FTestField>();
			Camera = MakeUnique<FOffscreenCamera>(Field->World, 1280, 720);
			LabField::Build(Field->World);
			Referee = Field->World->SpawnActor<AOneOnOneReferee>();
			Chase = Field->World->SpawnActor<AChaseCamera>();
			Referee->StartMatch(Seed);
			while (Referee->GetMatch().Side(0).Carries + Referee->GetMatch().Side(1).Carries < Carry && Referee->GetPhase() != AOneOnOneReferee::EPhase::Final)
			{
				Field->Step(1.f / 60);
			}
			while (Referee->GetPhase() != AOneOnOneReferee::EPhase::Live && Referee->GetPhase() != AOneOnOneReferee::EPhase::Final)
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
			const AAthlete* Carrier = Referee->GetPlayer(Referee->GetCarrierSide());
			const AAthlete* Defender = Referee->GetPlayer(1 - Referee->GetCarrierSide());
			if (bChase)
			{
				Chase->Follow(bDefend ? Defender : Carrier, bDefend ? Carrier : Defender, bDefend);
				Camera->Aim(Chase->GetActorLocation(), Chase->GetActorLocation() + Chase->GetActorForwardVector() * 100, Chase->GetCameraComponent()->FieldOfView);
				return;
			}
			const FVector A = Carrier->CentreOfMass();
			const FVector B = Defender->CentreOfMass();
			FVector Middle = A + (B - A).GetClampedToMaxSize(250) * 0.5;
			Middle.Z = 85;
			Camera->Aim(Middle + FVector(-60, -560, 60), Middle, 42);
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
				const AAthlete* Carrier = Referee->GetPlayer(Referee->GetCarrierSide());
				const AAthlete* Defender = Referee->GetPlayer(1 - Referee->GetCarrierSide());
				UE_LOG(LogTemp, Display, TEXT("FILM %03d %.2f s: carrier %s, defender %s with %d hands holding, call %d"), Taken, Live, Carrier->IsDown() ? TEXT("down") : Carrier->IsUp() ? TEXT("up") : TEXT("falling"),
					Defender->IsDown() ? TEXT("down") : Defender->IsUp() ? TEXT("up") : TEXT("falling"), Defender->HandsHolding(), static_cast<int32>(Referee->GetCarry().GetCall()));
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

	FAutoConsoleCommand FilmCommand(TEXT("lev.FilmGame"), TEXT("lev.FilmGame <file without extension> <seed> <carry, from 0> <from second> <pictures> <seconds between> [chase|defend] [quit]: saves pictures of the computer playing itself."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() < 6 || !FApp::CanEverRender())
		{
			UE_LOG(LogTemp, Display, TEXT("FILM needs six arguments and an editor that draws"));
			return;
		}
		FFilm* Film = new FFilm;
		Film->Path = ToolFile(Args[0]);
		Film->Seed = FCString::Atoi(*Args[1]);
		Film->Carry = FCString::Atoi(*Args[2]);
		Film->From = FCString::Atof(*Args[3]);
		Film->Pictures = FCString::Atoi(*Args[4]);
		Film->Gap = FCString::Atof(*Args[5]);
		Film->bDefend = Args.Contains(TEXT("defend"));
		Film->bChase = Film->bDefend || Args.Contains(TEXT("chase"));
		Film->bQuit = Args.Contains(TEXT("quit"));
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(Film, &FFilm::Tick));
	}));
}

#endif
