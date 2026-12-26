using UnrealBuildTool;

public class SawHimselfOutTarget : TargetRules
{
	public SawHimselfOutTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SawHimselfOut");
	}
}
