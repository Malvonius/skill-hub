using UnrealBuildTool;

public class TiefseeKolonieTarget : TargetRules
{
	public TiefseeKolonieTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TiefseeKolonie");
	}
}
