#pragma once

#include "PlayerIntent.h"

class APlayerController;

/** Turns keys and sticks into intent. A person steers a player in exactly the same way as the computer does. */
namespace HumanControl
{
	/** What the movement keys or the stick say, seen from behind the player: X is forward, Y is right, no longer than 1. */
	FVector Stick(const APlayerController& Player);

	/** Move is where the stick points in the world, which depends on the camera. The hands do what helps: with the ball they keep someone away, without it they wrap him up. */
	FPlayerIntent Read(const APlayerController& Player, const FVector& Move, bool bBallCarrier);
}
