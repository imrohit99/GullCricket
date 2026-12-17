using UnrealBuildTool;

public class GullCricketTarget : TargetRules
{
	public GullCricketTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GullCricket");
	}
}
