#include "LabHud.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

void ALabHud::Show(const APlayerController* Player, const FString& Status, const FLinearColor& StatusColor, const FString& Help)
{
	if (ALabHud* Hud = Player ? Cast<ALabHud>(Player->GetHUD()) : nullptr)
	{
		Hud->StatusText = Status;
		Hud->HelpText = Help;
		Hud->Color = StatusColor;
	}
}

void ALabHud::DrawHUD()
{
	Super::DrawHUD();
	DrawRect(FLinearColor(0, 0, 0, 0.55f), 0, 0, 1100, 74);
	DrawText(StatusText, Color, 16, 10, GEngine->GetLargeFont(), 1.2f);
	DrawText(HelpText, FLinearColor(0.85f, 0.85f, 0.85f), 16, 46, GEngine->GetMediumFont());
}
