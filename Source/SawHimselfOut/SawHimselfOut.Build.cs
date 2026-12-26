using UnrealBuildTool;

public class SawHimselfOut : ModuleRules
{
	public SawHimselfOut(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "NavigationSystem" });
		PrivateDependencyModuleNames.AddRange(new[] { "ApplicationCore", "Slate", "SlateCore", "AudioMixer", "Json" });
	}
}
