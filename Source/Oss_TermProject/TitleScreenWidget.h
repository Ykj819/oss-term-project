// Title screen (Slate), shown by the player character when the level starts (game paused): black background, the
// user's hand-painted images (/Game/UI/Title/T_Title_*, Tools/import_title_images.py): logo + NEW GAME (deletes the
// save and reloads the level, which then skips the title once) / CONTINUE (only with a save: the save was already
// applied in BeginPlay, so it just closes) / SETTING (the pause menu's settings page) / QUIT GAME.
// Version top right, credit bottom right.

#pragma once

#include "CoreMinimal.h"

class SWidget;
class AOss_TermProjectCharacter;

namespace TitleScreenWidget
{
	TSharedRef<SWidget> Create(AOss_TermProjectCharacter* Character, bool bHasSave);
}
