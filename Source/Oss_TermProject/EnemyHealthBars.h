// Health bars over normal enemies, drawn on the screen with the user's hand-drawn paint bar (HandDrawnUI BarHP /
// BarTrail): every AEnemyCharacter whose GetHealthBarInfo is true, projected from its world bar position (size follows
// the distance like the old 3D bar), hidden behind walls (visibility trace) and beyond MaxDistance. Damage trail per
// enemy. One full-viewport widget, added by the player character under the HUD. Replaces the 3D cube bars.

#pragma once

#include "CoreMinimal.h"

class SWidget;
class UWorld;

namespace EnemyHealthBars
{
	TSharedRef<SWidget> Create(UWorld* World);
}
