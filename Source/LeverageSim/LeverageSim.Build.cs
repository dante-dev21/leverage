using UnrealBuildTool;

// Pure football physics maths. Must never depend on Engine.
public class LeverageSim : ModuleRules
{
	public LeverageSim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}
