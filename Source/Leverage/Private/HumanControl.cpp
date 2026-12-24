#include "HumanControl.h"
#include "GameFramework/PlayerController.h"

namespace
{
	float Down(const APlayerController& Player, const FKey& Key)
	{
		return Player.IsInputKeyDown(Key) ? 1.f : 0.f;
	}
}

FVector HumanControl::Stick(const APlayerController& Player)
{
	const FVector Move(
		Down(Player, EKeys::W) - Down(Player, EKeys::S) + Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
		Down(Player, EKeys::D) - Down(Player, EKeys::A) + Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftX), 0);
	return Move.SizeSquared() < 0.02 ? FVector::ZeroVector : Move.GetClampedToMaxSize(1.0);
}

FPlayerIntent HumanControl::Read(const APlayerController& Player, const FVector& Move, bool bBallCarrier)
{
	FPlayerIntent Intent;
	Intent.Move = Move;
	Intent.PadLevel = FMath::Max(Down(Player, EKeys::LeftControl), Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis));
	const bool bHands = Player.IsInputKeyDown(EKeys::LeftMouseButton) || Player.IsInputKeyDown(EKeys::Gamepad_FaceButton_Left);
	Intent.bWrap = bHands && !bBallCarrier;
	Intent.bStiffArm = bHands && bBallCarrier;
	return Intent;
}
