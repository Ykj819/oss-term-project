// Player options, see GameOptions.h

#include "GameOptions.h"
#include "AudioDevice.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* Section = TEXT("OssOptions");

	GameOptions::FValues& Storage()
	{
		static GameOptions::FValues Values;
		static bool bLoaded = false;
		if (!bLoaded && GConfig)
		{
			bLoaded = true;
			// a UI scale saved before the default became 1.4 (version 2) is dropped
			int32 Version = 0;
			GConfig->GetInt(Section, TEXT("Version"), Version, GGameUserSettingsIni);
			if (Version >= 2)
			{
				GConfig->GetFloat(Section, TEXT("UIScale"), Values.UIScale, GGameUserSettingsIni);
			}
			GConfig->GetFloat(Section, TEXT("MasterVolume"), Values.MasterVolume, GGameUserSettingsIni);
			GConfig->GetFloat(Section, TEXT("MouseSensitivity"), Values.MouseSensitivity, GGameUserSettingsIni);
			Values.UIScale = FMath::Clamp(Values.UIScale, GameOptions::MinUIScale, GameOptions::MaxUIScale);
			Values.MasterVolume = FMath::Clamp(Values.MasterVolume, 0.f, 1.f);
			Values.MouseSensitivity = FMath::Clamp(Values.MouseSensitivity, 0.1f, 5.f);
		}
		return Values;
	}
}

GameOptions::FValues& GameOptions::Get()
{
	return Storage();
}

void GameOptions::Save()
{
	if (!GConfig)
	{
		return;
	}
	const FValues& V = Get();
	GConfig->SetInt(Section, TEXT("Version"), 2, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("UIScale"), V.UIScale, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MasterVolume"), V.MasterVolume, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MouseSensitivity"), V.MouseSensitivity, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void GameOptions::ApplyAll(UWorld* World)
{
	ApplyUIScale();
	ApplyVolume(World);
}

void GameOptions::ApplyUIScale()
{
	// the game viewport's DPI scale reads this every frame, so every viewport widget (HUD, menus, UMG) follows
	GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = Get().UIScale;
}

void GameOptions::ApplyVolume(UWorld* World)
{
	if (FAudioDevice* Audio = World ? World->GetAudioDeviceRaw() : nullptr)
	{
		Audio->SetTransientPrimaryVolume(Get().MasterVolume);
	}
}
