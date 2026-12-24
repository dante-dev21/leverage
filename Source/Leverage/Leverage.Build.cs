using UnrealBuildTool;

public class Leverage : ModuleRules
{
	public Leverage(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each file is compiled on its own, so that the private helpers of two files may share a name.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "LeverageSim", "LeverageRules" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Chaos", "MeshDescription", "PhysicsCore", "RenderCore", "RHI", "Slate", "SlateCore", "StaticMeshDescription" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}
	}
}
