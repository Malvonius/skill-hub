using UnrealBuildTool;

public class TiefseeKolonieEditorTarget : TargetRules
{
	public TiefseeKolonieEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TiefseeKolonie");
	}
}
