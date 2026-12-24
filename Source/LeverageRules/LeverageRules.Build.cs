using UnrealBuildTool;

// The rules of the game. They watch and report. Must never depend on Engine or touch a player.
public class LeverageRules : ModuleRules
{
	public LeverageRules(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}
