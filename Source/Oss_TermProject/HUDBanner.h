// Full-width screen banners ("YOU DIED", "GREAT ENEMY FELLED"): dark band across the middle of the screen, big spaced
// letters that fade in, grow slowly and fade out. Slate, no assets. Runs on real time (works while paused / slowed).

#pragma once

#include "CoreMinimal.h"

namespace HUDBanner
{
	/** Shows Text over the game viewport of WorldContext's world for Duration seconds (replaces a banner still shown) */
	void Show(const UObject* WorldContext, const FText& Text, const FLinearColor& Color, float Duration = 4.f);

	/** Hand-drawn image (HandDrawnUI name) at Height in the band; Fallback text in Color when the image is missing */
	void ShowImage(const UObject* WorldContext, const FString& Image, float Height, const FText& Fallback, const FLinearColor& Color,
		float Duration = 5.f);

	/** "YOU DIED" in dark red */
	void ShowDeath(const UObject* WorldContext, float Duration = 4.f);

	/** "GREAT ENEMY FELLED" in gold */
	void ShowBossFelled(const UObject* WorldContext, float Duration = 5.f);
}
