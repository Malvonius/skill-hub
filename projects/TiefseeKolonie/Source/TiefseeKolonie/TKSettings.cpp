#include "TKSettings.h"

#include "GameFramework/GameUserSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* const Section = TEXT("TiefseeKolonie.Settings");
}

FTKSettings& FTKSettings::Get()
{
	static FTKSettings Settings = []
	{
		FTKSettings Loaded;
		Loaded.Load();
		return Loaded;
	}();
	return Settings;
}

void FTKSettings::Load()
{
	if (!GConfig)
	{
		return;
	}
	GConfig->GetFloat(Section, TEXT("FieldOfView"), FieldOfView, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	// A hand-edited ini must not break the camera.
	FieldOfView = FMath::Clamp(FieldOfView, 60.f, 120.f);
	MouseSensitivity = FMath::Clamp(MouseSensitivity, 0.05f, 3.f);
}

void FTKSettings::Save() const
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetFloat(Section, TEXT("FieldOfView"), FieldOfView, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MouseSensitivity"), MouseSensitivity, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

int32 FTKSettings::GetQuality()
{
	const UGameUserSettings* User = UGameUserSettings::GetGameUserSettings();
	return User ? User->GetOverallScalabilityLevel() : -1;
}

void FTKSettings::SetQuality(int32 Level)
{
	if (UGameUserSettings* User = UGameUserSettings::GetGameUserSettings())
	{
		User->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
		User->ApplySettings(false); // also saves to GameUserSettings.ini
	}
}
