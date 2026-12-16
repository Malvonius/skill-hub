#pragma once

#include "CoreMinimal.h"

/** Player options (FOV, mouse, graphics), kept in GameUserSettings.ini. Read live by the diver. */
struct FTKSettings
{
	float FieldOfView = 92.f;      // degrees
	float MouseSensitivity = 0.6f;
	bool bInvertY = false;

	static FTKSettings& Get();
	void Save() const;

	/** Engine scalability 0 (low) .. 3 (epic); -1 when the ini holds a custom mix. */
	static int32 GetQuality();
	static void SetQuality(int32 Level);

private:
	void Load();
};
