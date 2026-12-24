#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LabGameMode.generated.h"

class AFootballPlayer;

/** Physics test lab. Builds a field, a runner and three defenders in code, so it needs no map asset. */
UCLASS()
class LEVERAGE_API ALabGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALabGameMode();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	void BuildField();
	AFootballPlayer* SpawnPlayer(const FVector& Location, float Yaw, const struct FAthleteProfile& Profile, const FLinearColor& Jersey);

	UPROPERTY() TObjectPtr<AFootballPlayer> Runner;
	UPROPERTY() TArray<TObjectPtr<AFootballPlayer>> Defenders;
};
