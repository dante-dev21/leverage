using UnrealBuildTool;

public class Leverage : ModuleRules
{
	public Leverage(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "LeverageSim" });
		PrivateDependencyModuleNames.AddRange(new string[] { "PhysicsCore" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
