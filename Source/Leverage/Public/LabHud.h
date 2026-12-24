#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LabHud.generated.h"

/** Plain text readout for the labs. */
UCLASS()
class LEVERAGE_API ALabHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	static void Show(const APlayerController* Player, const FString& Status, const FLinearColor& StatusColor, const FString& Help);

private:
	FString StatusText;
	FString HelpText;
	FLinearColor Color = FLinearColor::White;
};
