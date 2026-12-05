// Player options from the pause menu's SETTING page: UI scale (whole game UI, via UUserInterfaceSettings::ApplicationScale),
// master volume, mouse sensitivity. Saved in GameUserSettings.ini, section [OssOptions].

#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace GameOptions
{
	struct FValues
	{
		float UIScale = 1.4f;
		float MasterVolume = 1.f;
		float MouseSensitivity = 1.f;
	};

	constexpr float MinUIScale = 1.0f;
	constexpr float MaxUIScale = 2.5f;

	/** Current values (loaded from the ini on first use) */
	FValues& Get();

	/** Writes the values to GameUserSettings.ini */
	void Save();

	/** Applies UI scale + volume (call at game start and after a change) */
	void ApplyAll(UWorld* World);
	void ApplyUIScale();
	void ApplyVolume(UWorld* World);
}
