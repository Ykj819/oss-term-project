// The user's hand-drawn UI images as Slate pieces. Textures: /Game/UI/HandDrawn/T_HD_<Name> (Tools/import_hand_ui.py,
// cleaned by Export/Blender/scripts/textures/prep_hand_ui.py), falling back to /Game/UI/Title/T_Title_<Name>
// (Logo, NewGame, Continue, Setting, QuitGame). Loaded once by path and kept (both folders are always cooked).

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateColor.h"
#include "Widgets/SWidget.h"

struct FSlateBrush;

namespace HandDrawnUI
{
	/** Brush of the named image, nullptr if the texture is missing */
	const FSlateBrush* Brush(const FString& Name);

	/** Pixel size of the named image ((0,0) if missing) */
	FVector2D Size(const FString& Name);

	/** The image at a fixed height (width from its aspect); a missing image gives an empty box */
	TSharedRef<SWidget> Image(const FString& Name, float Height, TAttribute<FSlateColor> Tint = FSlateColor(FLinearColor::White));

	/** A line of hand-drawn glyphs: 0-9 . % + x / and spaces (other characters are skipped) */
	TSharedRef<SWidget> Number(TAttribute<FString> Text, float Height, TAttribute<FSlateColor> Tint = FSlateColor(FLinearColor::White));

	/** The named (bar) image cut at Fraction of its width (0..1), drawn FullWidth x Height when Fraction is 1 */
	TSharedRef<SWidget> BarFill(const FString& Name, TAttribute<float> Fraction, TAttribute<float> FullWidth, float Height,
		TAttribute<FSlateColor> Tint = FSlateColor(FLinearColor::White));

	/** Image button: dim when idle, bright + slightly bigger when hovered / focused, faint when disabled */
	TSharedRef<SWidget> Button(const FString& Name, float Height, TAttribute<bool> bEnabled, TFunction<void()> OnClick);

	/** Image for an interaction prompt ("Rest", "Stand up", "Talk", "Interact"); empty when there is none */
	FString PromptImage(const FText& Prompt);

	/** Image for a boss name; empty when there is none */
	FString BossNameImage(const FText& Name);
}
