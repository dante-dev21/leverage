#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BodyLabGameMode.generated.h"

class AAthlete;

/** One athlete to shove around. Fly the camera with WASD and the mouse. */
UCLASS()
class LEVERAGE_API ABodyLabGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABodyLabGameMode();
	virtual void Tick(float DeltaSeconds) override;

	/** Puts a fresh athlete on the field. */
	void ResetAthlete();
	AAthlete* GetAthlete() const { return Athlete; }

protected:
	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	UPROPERTY() TObjectPtr<AAthlete> Athlete;
};
