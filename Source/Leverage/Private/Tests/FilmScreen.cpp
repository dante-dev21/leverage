// Takes pictures of the running game with its on-screen text, while keys are pressed as a person would. For checking the
// game without opening a window: run it with -game -RenderOffscreen.
#include "BlockReferee.h"
#include "OneOnOneReferee.h"
#include "ToolFile.h"
#include "Athlete.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

namespace
{
	struct FPress
	{
		FKey Key;
		float From; // seconds after the start of a carry
		float To;
		bool bDown = false;
	};

	struct FScreenFilm
	{
		FString Path;
		TArray<FPress> Presses;
		int32 Pictures = 20;
		float Gap = 0.25f;
		int32 SkipCarries = 0;
		bool bQuit = false;

		int32 Taken = 0;
		float Live = 0;
		float Since = 0;
		int32 Carries = -1;
		bool bWasSet = false;
		float Waited = 0;

		/** The game waits on its first page for a key. */
		void Begin(APlayerController* Player, float DeltaSeconds)
		{
			constexpr float ReadSeconds = 1;
			const bool bWaiting = Waited < ReadSeconds;
			Waited += DeltaSeconds;
			if (bWaiting && Waited >= ReadSeconds)
			{
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter, IE_Pressed, 1.f));
				Player->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter, IE_Released, 0.f));
			}
		}

		bool Tick(float DeltaSeconds)
		{
			UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
			APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			if (!Player)
			{
				return true;
			}
			const TActorIterator<AOneOnOneReferee> Referee(World);
			const TActorIterator<ABlockReferee> Drill(World);
			if (!Referee && !Drill)
			{
				return true;
			}
			if (Referee)
			{
				Begin(Player, DeltaSeconds);
			}
			const bool bSet = Referee ? Referee->GetPhase() == AOneOnOneReferee::EPhase::Set : Drill->GetPhase() == ABlockReferee::EPhase::Set;
			if (bSet && !bWasSet)
			{
				++Carries;
				Live = 0;
			}
			bWasSet = bSet;
			Live += bSet ? 0 : DeltaSeconds;
			for (FPress& Press : Presses)
			{
				const bool bDown = Live > Press.From && Live < Press.To;
				if (bDown != Press.bDown)
				{
					Press.bDown = bDown;
					Player->InputKey(FInputKeyEventArgs::CreateSimulated(Press.Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f));
				}
			}
			Since += DeltaSeconds;
			if (Carries >= SkipCarries && Since > Gap)
			{
				Since = 0;
				if (Path != TEXT("none"))
				{
					FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s_%03d.png"), *Path, Taken), true, false);
				}
				const AAthlete* Me = Referee ? Referee->GetPlayer(0) : Drill->GetPlayer(0);
				UE_LOG(LogTemp, Display, TEXT("SCREEN %03d carry %d, %.2f s, %.0f fps: me at %.1f %.1f m, %.1f m/s, %s"), Taken, Carries, Live, 1 / DeltaSeconds, Me->CentreOfMass().X / 100, Me->CentreOfMass().Y / 100, Me->CentreOfMassVelocity().Size2D() / 100, Me->IsUp() ? TEXT("up") : TEXT("down"));
				++Taken;
			}
			if (Taken > Pictures)
			{
				for (const FPress& Press : Presses)
				{
					if (Press.bDown)
					{
						Player->InputKey(FInputKeyEventArgs::CreateSimulated(Press.Key, IE_Released, 0.f));
					}
				}
				if (bQuit)
				{
					FPlatformMisc::RequestExit(false);
				}
				delete this;
				return false;
			}
			return true;
		}
	};

	FAutoConsoleCommand ScreenCommand(TEXT("lev.FilmScreen"), TEXT("lev.FilmScreen <file without extension> <pictures> <seconds between> <carries to skip> [key:from:to ...] [quit]: saves pictures of the running game while pressing keys. Each picture stalls the game for a moment. With none for a file it only logs."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() < 4)
		{
			UE_LOG(LogTemp, Display, TEXT("SCREEN needs four arguments"));
			return;
		}
		FScreenFilm* Film = new FScreenFilm;
		Film->Path = ToolFile(Args[0]);
		Film->Pictures = FCString::Atoi(*Args[1]);
		Film->Gap = FCString::Atof(*Args[2]);
		Film->SkipCarries = FCString::Atoi(*Args[3]);
		Film->bQuit = Args.Last() == TEXT("quit");
		for (int32 Index = 4; Index < Args.Num(); ++Index)
		{
			TArray<FString> Parts;
			if (Args[Index].ParseIntoArray(Parts, TEXT(":")) == 3)
			{
				Film->Presses.Add({FKey(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])});
			}
		}
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(Film, &FScreenFilm::Tick));
	}));
}

#endif
