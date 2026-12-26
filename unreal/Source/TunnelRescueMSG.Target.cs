using UnrealBuildTool;

// Xbox on PC: the game built against the Microsoft GDK, packaged as .msixvc for the Xbox PC app / Microsoft Store.
// Its settings live in Config/Windows/Custom/MSGameStore, so the plain Win64 build stays untouched.
public class TunnelRescueMSGTarget : TunnelRescueTarget
{
	public TunnelRescueMSGTarget(TargetInfo Target) : base(Target)
	{
		// Xbox Live services (OnlineSubsystemGDK) need real Partner Center IDs; enable bWithOSS once those exist.
		GDKExports.MakeMSGamingRuntimeTarget(this, Target, bUseCustomConfig: true, bWithOSS: false);
	}
}
