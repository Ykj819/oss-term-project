// Player HUD (Slate, the user's hand-drawn images via HandDrawnUI): health / stamina bars, potion slot, souls,
// interaction prompt. PotionColor is unused (the bottle is drawn); only the digits of SoulsText are shown.

#pragma once

#include "CoreMinimal.h"

class SWidget;
class UStatsComponent;

namespace PlayerStatsOverlay
{
	/** Top-left health (red, with a delayed yellow trail that shows the damage just taken) and stamina (green) bars;
	 *  bar length follows the max value. Bottom-left: potion slot (bottle in PotionColor + PotionCount, grey at 0).
	 *  Bottom-right: SoulsText. Bottom-centre: "[PromptKey] PromptText" box, hidden while PromptText is empty; above it
	 *  a pulsing red "!! [PromptKey] !!" alert while bShowAlert (a leech is on the player: mash the key). */
	TSharedRef<SWidget> Create(UStatsComponent* Stats, TAttribute<int32> PotionCount, FLinearColor PotionColor,
		TAttribute<FText> SoulsText, TAttribute<FText> PromptText, FText PromptKey, TAttribute<bool> bShowAlert);
}
