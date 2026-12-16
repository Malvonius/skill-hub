using UnrealBuildTool;

public class TiefseeKolonie : ModuleRules
{
	public TiefseeKolonie(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"Slate", "SlateCore",   // UI built in code, no widget assets
			"AudioMixer"            // USynthComponent: all sound is synthesized
		});
	}
}
