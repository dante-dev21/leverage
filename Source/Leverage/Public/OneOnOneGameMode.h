#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OneOnOneGameMode.generated.h"

class AChaseCamera;
class AMatchShow;
class AOneOnOneReferee;

/** The first game: you against the computer, taking turns to carry the ball. */
UCLASS()
class LEVERAGE_API AOneOnOneGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOneOnOneGameMode();
	virtual void Tick(float DeltaSeconds) override;
	AOneOnOneReferee* GetReferee() const { return Referee; }

protected:
	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {} // the referee sets the bodies up, and people steer them through intent

private:
	void StartMatch();

	UPROPERTY() TObjectPtr<AOneOnOneReferee> Referee;
	UPROPERTY() TObjectPtr<AChaseCamera> Camera;
	UPROPERTY() TObjectPtr<AMatchShow> Show;
	bool bWelcome = false; // the page with the rules is up
};
