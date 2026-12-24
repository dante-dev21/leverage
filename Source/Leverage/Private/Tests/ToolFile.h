#pragma once

#include "Misc/Paths.h"

/** Where a tool writes the file it was told to. A name without a folder goes into the project's Saved folder, not into the engine's. */
inline FString ToolFile(const FString& Name)
{
	return FPaths::ConvertRelativePathToFull(FPaths::IsRelative(Name) ? FPaths::Combine(FPaths::ProjectSavedDir(), Name) : Name);
}
