using UnrealBuildTool;

public class TunnelRescueTarget : TargetRules
{
	public TunnelRescueTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TunnelRescue");
	}
}
