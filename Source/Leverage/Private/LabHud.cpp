#include "LabHud.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

void ALabHud::Show(const APlayerController* Player, const FString& Status, const FLinearColor& StatusColor, const FString& Help, const FString& Banner)
{
	if (ALabHud* Hud = Player ? Cast<ALabHud>(Player->GetHUD()) : nullptr)
	{
		Hud->StatusText = Status;
		Hud->HelpText = Help;
		Hud->BannerText = Banner;
		Hud->Color = StatusColor;
	}
}

static constexpr float StatusHeight = 74.f;

void ALabHud::DrawHUD()
{
	Super::DrawHUD();
	float StatusWidth = 0;
	float HelpWidth = 0;
	float Tall = 0;
	GetTextSize(StatusText, StatusWidth, Tall, GEngine->GetLargeFont(), 1.2f);
	GetTextSize(HelpText, HelpWidth, Tall, GEngine->GetMediumFont());
	DrawRect(FLinearColor(0, 0, 0, 0.55f), 0, 0, FMath::Max(StatusWidth, HelpWidth) + 32, StatusHeight);
	DrawText(StatusText, Color, 16, 10, GEngine->GetLargeFont(), 1.2f);
	DrawText(HelpText, FLinearColor(0.85f, 0.85f, 0.85f), 16, 46, GEngine->GetMediumFont());
	if (!BannerText.IsEmpty())
	{
		constexpr float Scale = 3.f;
		float Width = 0;
		float Height = 0;
		GetTextSize(BannerText, Width, Height, GEngine->GetLargeFont(), Scale);
		const float Left = (Canvas->ClipX - Width) * 0.5f;
		const float Top = StatusHeight + 20; // clear of the players further down the field
		DrawRect(FLinearColor(0, 0, 0, 0.55f), Left - 30, Top - 12, Width + 60, Height + 24);
		DrawText(BannerText, FLinearColor::White, Left, Top, GEngine->GetLargeFont(), Scale);
	}
}
