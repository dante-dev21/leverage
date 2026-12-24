using UnrealBuildTool;

public class LeverageTarget : TargetRules
{
	public LeverageTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "LeverageSim", "LeverageRules", "Leverage" });
	}
}
