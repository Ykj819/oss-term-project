// Pause menu (Slate, no assets): CONTINUE / SETTING / TO TITLE / QUIT GAME. SETTING page: UI scale, master volume,
// mouse sensitivity (GameOptions, saved at once). Esc / P closes the settings page, then the menu.
// Opened by the player character (TogglePauseMenu: game paused, UI-only input focused on this widget).

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SWidgetSwitcher;

class SPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPauseMenu) : _SettingsOnly(false) {}
		SLATE_EVENT(FSimpleDelegate, OnContinue)
		SLATE_EVENT(FSimpleDelegate, OnToTitle)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
		/** World for applying the volume */
		SLATE_ARGUMENT(TWeakObjectPtr<UWorld>, World)
		/** Only the SETTING page (title screen): BACK / Esc call OnContinue */
		SLATE_ARGUMENT(bool, SettingsOnly)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedRef<SWidget> MakeMainPage();
	TSharedRef<SWidget> MakeSettingsPage();
	void ShowPage(int32 Index);

	FSimpleDelegate OnContinue;
	FSimpleDelegate OnToTitle;
	FSimpleDelegate OnQuit;
	TWeakObjectPtr<UWorld> World;
	TSharedPtr<SWidgetSwitcher> Pages;
	bool bSettingsOnly = false;

	/** UI scale shown on the slider while it is dragged (applied on release: the layout would move under the mouse) */
	float PendingUIScale = 1.f;
	bool bDraggingScale = false;
};
