#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BlockLabGameMode.generated.h"

class ABlockReferee;
class AChaseCamera;

/** The blocking drill: you and the computer take turns to block and to rush. */
UCLASS()
class LEVERAGE_API ABlockLabGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABlockLabGameMode();
	virtual void Tick(float DeltaSeconds) override;
	ABlockReferee* GetReferee() const { return Referee; }

protected:
	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {} // the referee sets the bodies up, and people steer them through intent

private:
	void StartMatch();

	UPROPERTY() TObjectPtr<ABlockReferee> Referee;
	UPROPERTY() TObjectPtr<AChaseCamera> Camera;
};
