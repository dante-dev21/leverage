#include "Show/MatchHud.h"
#include "Show/MatchShow.h"
#include "Athlete.h"
#include "OneOnOneReferee.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

using EPhase = AOneOnOneReferee::EPhase;

struct FKeyHelp
{
	const TCHAR* Key;
	const TCHAR* What;
};

namespace
{
	// What the keys do. The first page and the line at the bottom both read these.
	const FKeyHelp WithBall[] = {{TEXT("W A S D"), TEXT("run")}, {TEXT("Ctrl"), TEXT("get low and cover the ball")}, {TEXT("Left mouse"), TEXT("hold for a stiff arm")}};
	const FKeyHelp OnDefense[] = {{TEXT("W A S D"), TEXT("run")}, {TEXT("Ctrl"), TEXT("get low")}, {TEXT("Left mouse"), TEXT("hold to wrap him up")}};
	const FKeyHelp Always[] = {{TEXT("R"), TEXT("new match")}, {TEXT("M"), TEXT("sound")}, {TEXT("V"), TEXT("replays")}, {TEXT("B"), TEXT("quick feet")}, {TEXT("Tab"), TEXT("body lab")}};

	const TCHAR* const LevelNames[3] = {TEXT("easy"), TEXT("normal"), TEXT("hard")};

	constexpr int32 You = 0;
	constexpr int32 Yards = 20; // to the gold line

	const FLinearColor Dark(0.005f, 0.008f, 0.012f, 0.72f);
	const FLinearColor Paper(0.92f, 0.92f, 0.88f);
	const FLinearColor Quiet(0.62f, 0.63f, 0.62f);
	const FLinearColor Faint(0.5f, 0.52f, 0.53f);
	const FLinearColor Gold(1.f, 0.6f, 0.08f);
	const FLinearColor Red(0.9f, 0.16f, 0.09f);
	const FLinearColor SideColor[2] = {FLinearColor(0.02f, 0.42f, 0.42f), FLinearColor(0.6f, 0.45f, 0.26f)}; // after their jerseys

	constexpr float BoardTop = 24;
	constexpr float BoardWide = 820;
	constexpr float BoardTall = 78;
	constexpr float CallTop = 134;   // right under the board, clear of the players further down the field
	constexpr float KeysUp = 62;     // from the bottom
	constexpr float KeySize = 17;
	constexpr double SwitchSeconds = 1.8;

	FString YardsText(int32 Count)
	{
		return FString::Printf(TEXT("%d %s"), Count, Count == 1 ? TEXT("yard") : TEXT("yards"));
	}

	FLinearColor Faded(FLinearColor Color, float Strength)
	{
		Color.A *= Strength;
		return Color;
	}

	FSlateFontInfo Font(float Pixels, bool bBold)
	{
		return FSlateFontInfo(GEngine->GetLargeFont(), Pixels * 0.75f, bBold ? TEXT("Bold") : TEXT("Regular")); // fonts are measured in points
	}
}

void AMatchHud::Watch(const AOneOnOneReferee* InReferee, const AMatchShow* InShow)
{
	Referee = InReferee;
	Show = InShow;
}

FString AMatchHud::Name(int32 Side) const
{
	if (Referee->HumanSide == INDEX_NONE)
	{
		return Side == 0 ? TEXT("TEAL") : TEXT("SAND");
	}
	return Side == You ? TEXT("YOU") : TEXT("THEM");
}

float AMatchHud::Width(const FString& Text, float Size, bool bBold) const
{
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font(Size * Scale, bBold)).X / Scale;
}

float AMatchHud::Write(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Lean, bool bBold)
{
	const float Wide = Width(Text, Size, bBold);
	FCanvasTextItem Item(FVector2D((X - Wide * Lean) * Scale, Y * Scale), FText::FromString(Text), Font(Size * Scale, bBold), Color);
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.6f * Color.A), FVector2D(1, 1) * FMath::Max(1.f, Scale));
	Canvas->DrawItem(Item);
	return Wide;
}

void AMatchHud::Fill(float X, float Y, float Wide, float Tall, const FLinearColor& Color)
{
	DrawRect(Color, X * Scale, Y * Scale, Wide * Scale, Tall * Scale);
}

float AMatchHud::DrawKey(const FKeyHelp& Help, float X, float Y, float Size, float Strength, bool bHeld)
{
	const float Cap = Width(Help.Key, Size) + Size * 1.1f;
	Fill(X, Y, Cap, Size * 1.9f, bHeld ? Gold : Faded(Paper, 0.9f * Strength));
	Fill(X, Y + Size * 1.7f, Cap, Size * 0.2f, Faded(Faint, Strength));
	// Dark letters on a light key need no shadow.
	FCanvasTextItem Letters(FVector2D((X + Size * 0.55f) * Scale, (Y + Size * 0.22f) * Scale), FText::FromString(Help.Key), Font(Size * Scale, true), Faded(FLinearColor(0.02f, 0.02f, 0.03f), Strength));
	Canvas->DrawItem(Letters);
	return Cap + Size * 0.6f + Write(Help.What, X + Cap + Size * 0.6f, Y + Size * 0.22f, Size, bHeld ? Gold : Faded(Paper, Strength), 0, false);
}

void AMatchHud::DrawHUD()
{
	Super::DrawHUD();
	if (!Referee || !Show || !FSlateApplication::IsInitialized())
	{
		return;
	}
	Scale = Canvas->ClipY / 1080;
	Middle = Canvas->ClipX * 0.5f / Scale;
	const EPhase Phase = Referee->GetPhase();
	if (bWelcome)
	{
		DrawWelcome();
	}
	else if (Phase == EPhase::Final)
	{
		DrawEnd();
	}
	else
	{
		DrawBoard();
		if (Show->IsReplaying())
		{
			DrawReplay();
		}
		else
		{
			DrawRun();
			DrawKeys();
			DrawCall();
		}
	}
	DrawSwitches();
}

void AMatchHud::DrawBoard()
{
	const OneOnOne::FMatch& Match = Referee->GetMatch();
	const float Left = Middle - BoardWide * 0.5f;
	Fill(Left, BoardTop, BoardWide, BoardTall, Dark);
	constexpr float Numbers = 72; // from the middle of the board to the touchdowns
	constexpr float Names = 368;  // and to the names
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const OneOnOne::FSide& Score = Match.Side(Side);
		const float Out = Side == 0 ? -1 : 1;
		const float Lean = Side == 0 ? 0 : 1;
		const bool bBall = Side == Referee->GetCarrierSide();
		Fill(Middle + Out * BoardWide * 0.5f - (Side == 0 ? 0 : 10), BoardTop, 10, BoardTall, SideColor[Side]);
		Write(Name(Side), Middle + Out * Names, BoardTop + 9, 30, Paper, Lean);
		Write(FString::FromInt(Score.Touchdowns), Middle + Out * Numbers, BoardTop + 6, 50, Score.Touchdowns > 0 ? Gold : Paper, 0.5f);
		Write(YardsText(Score.Yards), Middle + Out * 200, BoardTop + 22, 22, Quiet, 0.5f, false);
		// One mark for each carry, filled once it is used.
		constexpr float Mark = 20;
		for (int32 Carry = 0; Carry < OneOnOne::CarriesEach; ++Carry)
		{
			const float X = Middle + Out * (Names - Carry * (Mark + 5)) - (Side == 0 ? 0 : Mark);
			const bool bNow = bBall && Carry == Score.Carries;
			Fill(X, BoardTop + 53, Mark, 6, bNow ? Gold : Carry < Score.Carries ? SideColor[Side] : Faded(Faint, 0.35f));
		}
	}
	Write(TEXT("TD"), Middle, BoardTop + 22, 22, Faint, 0.5f);
}

void AMatchHud::DrawRun()
{
	const int32 Side = Referee->GetCarrierSide();
	const float Left = Middle - BoardWide * 0.5f;
	const float Top = BoardTop + BoardTall + 8;
	const float Gained = FMath::Clamp(Referee->GetCarry().Yards() / Yards, 0.0, 1.0);
	Fill(Left, Top, BoardWide, 10, Dark);
	Fill(Left, Top, BoardWide * Gained, 10, SideColor[Side]);
	Fill(Left + BoardWide - 8, Top - 3, 8, 16, Gold);
	if (Referee->GetPhase() == EPhase::Live)
	{
		const FString Count = YardsText(Referee->GetCarry().WholeYards());
		const float Wide = Width(Count, 28) + 28;
		const float X = FMath::Clamp(Left + BoardWide * Gained - Wide * 0.5f, Left, Left + BoardWide - Wide);
		Fill(X, Top + 14, Wide, 42, Dark);
		Write(Count, X + Wide * 0.5f, Top + 16, 28, Paper, 0.5f);
	}
}

AMatchHud::FCallText AMatchHud::ReadCall() const
{
	const int32 Side = Referee->GetCarrierSide();
	const OneOnOne::FCarry& Carry = Referee->GetCarry();
	const FString Gain = YardsText(Carry.WholeYards());
	switch (Carry.GetCall())
	{
	case OneOnOne::ECall::Touchdown:
		return {TEXT("TOUCHDOWN"), FString(), Gold};
	case OneOnOne::ECall::Tackled:
		return {TEXT("TACKLED"), Gain, SideColor[Side]};
	case OneOnOne::ECall::OutOfBounds:
		return {TEXT("OUT OF BOUNDS"), Gain, SideColor[Side]};
	case OneOnOne::ECall::NoProgress:
		return {TEXT("STOPPED"), Gain, SideColor[Side]};
	case OneOnOne::ECall::Fumble:
		return {TEXT("FUMBLE"), TEXT("the carry counts for nothing"), Red};
	default:
		break;
	}
	if (Referee->GetPhase() != EPhase::Set)
	{
		return FCallText();
	}
	if (Referee->HumanSide == INDEX_NONE)
	{
		return {Name(Side) + TEXT(" HAS THE BALL"), FString(), SideColor[Side]};
	}
	return Side == You ? FCallText{TEXT("YOUR BALL"), TEXT("get it over the gold line"), SideColor[Side]} : FCallText{TEXT("STOP HIM"), TEXT("bring him down before the gold line"), SideColor[Side]};
}

void AMatchHud::DrawCall()
{
	const auto [Call, Detail, Color] = ReadCall();
	if (Call.IsEmpty())
	{
		return;
	}
	const float Wide = FMath::Max(Width(Call, 60), Width(Detail, 26, false)) + 90;
	const float Tall = Detail.IsEmpty() ? 94 : 128;
	Fill(Middle - Wide * 0.5f, CallTop, Wide, Tall, Dark);
	Fill(Middle - Wide * 0.5f, CallTop, Wide, 6, Color);
	Write(Call, Middle, CallTop + 10, 60, Color == Gold ? Gold : Paper, 0.5f);
	Write(Detail, Middle, CallTop + 84, 26, Paper, 0.5f, false);
}

void AMatchHud::DrawKeys()
{
	const TConstArrayView<FKeyHelp> Moves = Referee->GetCarrierSide() == You ? MakeConstArrayView(WithBall) : MakeConstArrayView(OnDefense);
	if (Referee->HumanSide == INDEX_NONE)
	{
		return;
	}
	// Plain to see for the first turn on each side, and out of the way afterwards.
	const bool bFirst = Show->GetResults().Num() < 2;
	const float Size = bFirst ? KeySize * 1.35f : KeySize;
	const float Strength = bFirst ? 1.f : 0.6f;
	const float Y = 1080 - (bFirst ? KeysUp + 14 : KeysUp);
	auto Length = [&](const FKeyHelp& Help) { return Width(Help.Key, Size) + Size * 1.7f + Width(Help.What, Size, false); };
	constexpr float Apart = 34;
	float Wide = -Apart;
	for (const FKeyHelp& Help : Moves)
	{
		Wide += Length(Help) + Apart;
	}
	float X = Middle - Wide * 0.5f;
	Fill(X - 18, Y - 10, Wide + 36, Size * 1.9f + 20, Faded(Dark, Strength));
	// What he is told to do right now lights up, in the order of the lists above.
	const AAthlete* Me = Referee->GetPlayer(You);
	const FPlayerIntent Told = Me ? Me->Intent : FPlayerIntent();
	const bool bHeld[] = {false, Told.PadLevel > 0.5f, Told.bStiffArm || Told.bWrap};
	static_assert(UE_ARRAY_COUNT(WithBall) == UE_ARRAY_COUNT(bHeld) && UE_ARRAY_COUNT(OnDefense) == UE_ARRAY_COUNT(bHeld));
	for (int32 Index = 0; Index < Moves.Num(); ++Index)
	{
		X += DrawKey(Moves[Index], X, Y, Size, Strength, bHeld[Index]) + Apart;
	}
}

void AMatchHud::DrawReplay()
{
	const auto [Call, Detail, Color] = ReadCall();
	constexpr float Left = 48;
	const float Broad = FMath::Max3(Width(Call, 38), Width(Detail, 24, false), Width(TEXT("REPLAY"), 24)) + 60;
	const float Tall = Detail.IsEmpty() ? 100 : 132;
	Fill(Left, BoardTop, Broad, Tall, Dark);
	Fill(Left, BoardTop, 10, Tall, Red);
	Write(TEXT("REPLAY"), Left + 30, BoardTop + 10, 24, Quiet);
	Write(Call, Left + 30, BoardTop + 40, 38, Color == Gold ? Gold : Paper);
	Write(Detail, Left + 30, BoardTop + 92, 24, Paper, 0, false);
	const FString Hint = TEXT("any key: go on      V: no more replays");
	const float Wide = Width(Hint, 22, false) + 40;
	Fill(Middle - Wide * 0.5f, 1080 - 66, Wide, 42, Dark);
	Write(Hint, Middle, 1080 - 60, 22, Paper, 0.5f, false);
}

void AMatchHud::DrawSwitches()
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (bSound != AMatchShow::WantsSound())
	{
		bSound = !bSound;
		SwitchedAt = Now;
		Switched = bSound ? TEXT("sound on") : TEXT("sound off");
	}
	if (bReplays != AMatchShow::WantsReplays())
	{
		bReplays = !bReplays;
		SwitchedAt = Now;
		Switched = bReplays ? TEXT("replays on") : TEXT("replays off");
	}
	if (bQuickFeet != AMatchShow::WantsQuickFeet())
	{
		bQuickFeet = !bQuickFeet;
		SwitchedAt = Now;
		Switched = bQuickFeet ? TEXT("Quick feet: on") : TEXT("Quick feet: off");
	}
	if (Level != AOneOnOneReferee::GetLevel())
	{
		Level = AOneOnOneReferee::GetLevel();
		SwitchedAt = Now;
		Switched = LevelNames[Level] + FString(bWelcome ? TEXT("") : TEXT(", from the next carry"));
	}
	if (Now - SwitchedAt < SwitchSeconds)
	{
		const float Right = Middle * 2 - 48;
		const float Wide = Width(Switched, 26) + 40;
		Fill(Right - Wide, BoardTop, Wide, 50, Dark);
		Write(Switched, Right - 20, BoardTop + 9, 26, Paper, 1);
	}
	else if (bQuickFeet)
	{
		Write(TEXT("Quick feet"), Middle * 2 - 68, BoardTop + 12, 20, Paper, 1); // it changes how the game plays, so it stays on the screen
	}
}

void AMatchHud::DrawWelcome()
{
	constexpr float Wide = 1180;
	constexpr float Tall = 710;
	const float Left = Middle - Wide * 0.5f;
	const float Top = 540 - Tall * 0.5f;
	Fill(0, 0, Middle * 2, 1080, FLinearColor(0, 0, 0, 0.35f));
	Fill(Left, Top, Wide, Tall, FLinearColor(0.005f, 0.008f, 0.012f, 0.88f));
	Fill(Left, Top, Wide, 8, Gold);
	Write(TEXT("ONE ON ONE"), Middle, Top + 28, 62, Paper, 0.5f);
	Write(TEXT("Carry the ball 20 yards, over the gold line. Then stop him from doing the same."), Middle, Top + 118, 26, Paper, 0.5f, false);
	Write(TEXT("Five carries each. Most touchdowns wins, then most yards. The white lines are out of bounds."), Middle, Top + 154, 26, Paper, 0.5f, false);

	const float Rows = Top + 232;
	auto Column = [&](const TCHAR* Title, TConstArrayView<FKeyHelp> Keys, const FString& Tip, float X, const FLinearColor& Color)
	{
		Fill(X, Rows - 8, 500, 4, Color);
		Write(Title, X, Rows + 4, 28, Paper);
		float Y = Rows + 52;
		for (const FKeyHelp& Help : Keys)
		{
			DrawKey(Help, X, Y, 23, 1);
			Y += 56;
		}
		Write(Tip, X, Rows + 226, 21, Faint, 0, false);
	};
	Column(TEXT("WITH THE BALL"), WithBall, TEXT("Cut early, while he is still 5 metres away."), Left + 60, SideColor[0]);
	Column(TEXT("ON DEFENSE"), OnDefense, TEXT("Run through him, and wrap just before you hit."), Middle + 30, SideColor[1]);

	Write(TEXT("Opponent"), Left + 60, Rows + 278, 23, Paper);
	float X = Left + 190;
	for (int32 Choice = 0; Choice < 3; ++Choice)
	{
		const bool bChosen = Choice == AOneOnOneReferee::GetLevel();
		const FString Digit = FString::FromInt(Choice + 1);
		const float Long = DrawKey({*Digit, LevelNames[Choice]}, X, Rows + 274, 23, bChosen ? 1.f : 0.45f);
		Fill(X, Rows + 322, bChosen ? Long : 0, 4, Gold);
		X += Long + 34;
	}
	X = Left + 60;
	for (const FKeyHelp& Help : Always)
	{
		X += DrawKey(Help, X, Top + Tall - 112, 18, 0.8f) + 34;
	}
	Write(TEXT("Press any other key to start"), Middle, Top + Tall - 60, 32, Gold, 0.5f);
}

void AMatchHud::DrawEnd()
{
	const OneOnOne::FMatch& Match = Referee->GetMatch();
	const int32 Winner = Match.Winner();
	const bool bWatching = Referee->HumanSide == INDEX_NONE;
	constexpr float Wide = 1180;
	constexpr float Tall = 560;
	const float Left = Middle - Wide * 0.5f;
	const float Top = 540 - Tall * 0.5f;
	Fill(0, 0, Middle * 2, 1080, FLinearColor(0, 0, 0, 0.35f));
	Fill(Left, Top, Wide, Tall, FLinearColor(0.005f, 0.008f, 0.012f, 0.88f));
	Fill(Left, Top, Wide, 8, Winner == INDEX_NONE ? Faint : SideColor[Winner]);

	const FString Title = Winner == INDEX_NONE ? TEXT("A TIE") : bWatching ? Name(Winner) + TEXT(" WINS") : Winner == You ? TEXT("YOU WIN") : TEXT("YOU LOSE");
	Write(Title, Middle, Top + 26, 76, Winner == You && !bWatching ? Gold : Paper, 0.5f);
	const int32 Touchdowns = FMath::Abs(Match.Side(0).Touchdowns - Match.Side(1).Touchdowns);
	const int32 Behind = FMath::Abs(Match.Side(0).Yards - Match.Side(1).Yards);
	const FString Reason = Winner == INDEX_NONE ? FString(TEXT("same touchdowns, same yards")) : Touchdowns > 0
		? FString::Printf(TEXT("by %d %s"), Touchdowns, Touchdowns == 1 ? TEXT("touchdown") : TEXT("touchdowns"))
		: FString::Printf(TEXT("level on touchdowns, ahead by %s"), *YardsText(Behind));
	Write(Reason, Middle, Top + 124, 28, Paper, 0.5f, false);

	constexpr float Cell = 122;
	const float Cells = Left + 220;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Y = Top + 196 + Side * 118;
		Fill(Left + 40, Y, Wide - 80, 100, FLinearColor(1, 1, 1, 0.05f));
		Fill(Left + 40, Y, 10, 100, SideColor[Side]);
		Write(Name(Side), Left + 72, Y + 28, 36, Paper);
		int32 Carry = 0;
		for (const AMatchShow::FResult& Result : Show->GetResults())
		{
			if (Result.Side != Side)
			{
				continue;
			}
			const float X = Cells + Carry * Cell;
			const bool bScored = Result.Call == OneOnOne::ECall::Touchdown;
			const bool bLost = Result.Call == OneOnOne::ECall::Fumble;
			Fill(X, Y + 14, Cell - 10, 72, FLinearColor(1, 1, 1, 0.07f));
			Write(bScored ? FString(TEXT("TD")) : bLost ? FString(TEXT("0")) : FString::FromInt(Result.Yards), X + (Cell - 10) * 0.5f, Y + 14, 34, bScored ? Gold : Paper, 0.5f);
			const TCHAR* How = bScored ? TEXT("touchdown") : bLost ? TEXT("fumble") : Result.Call == OneOnOne::ECall::OutOfBounds ? TEXT("out") : Result.Call == OneOnOne::ECall::Tackled ? TEXT("tackled") : TEXT("stopped");
			Write(How, X + (Cell - 10) * 0.5f, Y + 58, 16, bLost ? Red : Faint, 0.5f, false);
			++Carry;
		}
		Write(FString::Printf(TEXT("%d TD"), Match.Side(Side).Touchdowns), Left + Wide - 64, Y + 14, 34, Paper, 1);
		Write(YardsText(Match.Side(Side).Yards), Left + Wide - 64, Y + 58, 20, Faint, 1, false);
	}
	Write(TEXT("Press R to play again"), Middle, Top + Tall - 74, 34, Gold, 0.5f);
}
