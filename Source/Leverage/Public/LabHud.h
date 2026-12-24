#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LabHud.generated.h"

/** Plain text readout. */
UCLASS()
class LEVERAGE_API ALabHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	static void Show(const APlayerController* Player, const FString& Status, const FLinearColor& StatusColor, const FString& Help, const FString& Banner = FString());

private:
	FString StatusText;
	FString HelpText;
	FString BannerText;
	FLinearColor Color = FLinearColor::White;
};
