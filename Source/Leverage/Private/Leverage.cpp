#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "Editor.h"
#include "Misc/CoreDelegates.h"
#endif

class FLeverageModule : public FDefaultGameModuleImpl
{
#if WITH_EDITOR
public:
	virtual void StartupModule() override
	{
		// Unreal drops to a few frames per second when another window is in front. Keep a running lab at full speed.
		FCoreDelegates::GetOnPostEngineInit().AddLambda([]
		{
			if (GEditor)
			{
				GEditor->ShouldDisableCPUThrottlingDelegates.Add(UEditorEngine::FShouldDisableCPUThrottling::CreateLambda([] { return GEditor->PlayWorld != nullptr; }));
			}
		});
	}
#endif
};

IMPLEMENT_PRIMARY_GAME_MODULE(FLeverageModule, Leverage, "Leverage");
