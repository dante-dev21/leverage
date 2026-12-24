#pragma once

#include "CoreMinimal.h"

/** The field and light shared by every lab. Built in code, so there is no map asset to conflict over. */
namespace LabField
{
	/** SunYaw is the direction the light travels, in degrees. */
	void Build(UWorld* World, float SunYaw = 35.f);
	void OpenLab(const UObject* Context, const TCHAR* GameModeName);
	/** Commands sent from the editor arrive with the editor's world, so look for the running game. */
	UWorld* RunningGame();
}
