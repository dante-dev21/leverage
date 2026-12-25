#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MatchHud.generated.h"

class AMatchShow;
class AOneOnOneReferee;
struct FKeyHelp;

/** The board, the calls, the help and the end of a match of one on one. It reads the referee and the show, and draws. */
UCLASS()
class AMatchHud : public AHUD
{
	GENERATED_BODY()

public:
	void Watch(const AOneOnOneReferee* InReferee, const AMatchShow* InShow);
	/** The first page, with the rules and the keys. */
	bool bWelcome = false;

	virtual void DrawHUD() override;

private:
	struct FCallText
	{
		FString Call;
		FString Detail;
		FLinearColor Color = FLinearColor::White;
	};

	/** Sizes are for a picture 1080 lines tall and grow with it. Lean is 0 for text to the right of X, 0.5 around it and 1 to the left. Returns the width. */
	float Write(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Lean = 0, bool bBold = true);
	float Width(const FString& Text, float Size, bool bBold = true) const;
	void Fill(float X, float Y, float Wide, float Tall, const FLinearColor& Color);
	/** A key with what it does beside it. Returns the width. */
	float DrawKey(const FKeyHelp& Help, float X, float Y, float Size, float Strength, bool bHeld = false);

	void DrawBoard();
	void DrawRun();
	void DrawCall();
	void DrawKeys();
	void DrawWelcome();
	void DrawEnd();
	void DrawReplay();
	void DrawSwitches();

	FString Name(int32 Side) const;
	FCallText ReadCall() const;

	UPROPERTY() TObjectPtr<const AOneOnOneReferee> Referee;
	UPROPERTY() TObjectPtr<const AMatchShow> Show;
	float Scale = 1; // pixels for one of 1080 lines
	float Middle = 0;
	bool bSound = true;
	bool bReplays = true;
	bool bQuickFeet = false;
	int32 Level = 1;
	double SwitchedAt = -100;
	FString Switched; // what a key just did
};
