using UnrealBuildTool;

public class TunnelRescue : ModuleRules
{
	public TunnelRescue(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "Json", "SlateCore", "RenderCore", "ProceduralMeshComponent"
		});
	}
}
