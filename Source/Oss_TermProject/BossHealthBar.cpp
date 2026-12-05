// Souls-style boss health bar at the bottom of the screen (hand-drawn name + paint bar, HandDrawnUI).

#include "BossHealthBar.h"
#include "StatsComponent.h"
#include "DelayedBarValue.h"
#include "HandDrawnUI.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

void BossHealthBar::Show(UWorld* World, TSharedPtr<SWidget>& InOutWidget, const FText& BossName, UStatsComponent* Stats)
{
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (InOutWidget.IsValid() || !Viewport)
	{
		return;
	}

	TWeakObjectPtr<UStatsComponent> WeakStats(Stats);
	constexpr float BarWidth = 900.f;
	constexpr float BarHeight = 24.f;
	auto Fraction = [WeakStats]() -> float
	{
		const UStatsComponent* S = WeakStats.Get();
		return S && S->GetMaxHealth() > 0.f ? FMath::Clamp(S->GetHealth() / S->GetMaxHealth(), 0.f, 1.f) : 0.f;
	};
	TSharedRef<FDelayedBarValue> Trail = MakeShared<FDelayedBarValue>();
	Trail->MinRate = 0.06f;		// bar fractions / s

	// hand-drawn name when there is one, else text
	const FString NameImage = HandDrawnUI::BossNameImage(BossName);
	TSharedRef<SWidget> Name = !NameImage.IsEmpty() && HandDrawnUI::Brush(NameImage)
		? HandDrawnUI::Image(NameImage, 44.f)
		: StaticCastSharedRef<SWidget>(SNew(STextBlock)
			.Text(BossName)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
			.ColorAndOpacity(FLinearColor(0.95f, 0.9f, 0.75f))
			.ShadowOffset(FVector2D(1.f, 1.f)));

	InOutWidget = SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 100.f))
		.Visibility(EVisibility::HitTestInvisible)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 0.f, 0.f, 4.f)
			[
				Name
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(BarWidth).HeightOverride(BarHeight)
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						HandDrawnUI::BarFill(TEXT("BarHP"), 1.f, BarWidth, BarHeight, FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.6f)))
					]
					// delayed yellow trail: shows the damage just dealt, then drains
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						HandDrawnUI::BarFill(TEXT("BarTrail"), TAttribute<float>::CreateLambda([Fraction, Trail]() { return Trail->Update(Fraction()); }),
							BarWidth, BarHeight)
					]
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						HandDrawnUI::BarFill(TEXT("BarHP"), TAttribute<float>::CreateLambda(Fraction), BarWidth, BarHeight)
					]
				]
			]
		];

	Viewport->AddViewportWidgetContent(InOutWidget.ToSharedRef(), 9);
}

void BossHealthBar::Hide(UWorld* World, TSharedPtr<SWidget>& InOutWidget)
{
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (InOutWidget.IsValid() && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(InOutWidget.ToSharedRef());
	}
	InOutWidget.Reset();
}
