using UnrealBuildTool;

public class LeverageEditorTarget : TargetRules
{
	public LeverageEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "LeverageSim", "LeverageRules", "Leverage" });
	}
}
