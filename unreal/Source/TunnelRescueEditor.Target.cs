using UnrealBuildTool;

public class TunnelRescueEditorTarget : TargetRules
{
	public TunnelRescueEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TunnelRescue");
	}
}
