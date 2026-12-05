// Player HUD (Slate) from the user's hand-drawn images (HandDrawnUI): health / stamina bars, potion slot, souls,
// interaction prompt, leech alert.

#include "PlayerStatsOverlay.h"
#include "StatsComponent.h"
#include "DelayedBarValue.h"
#include "HandDrawnUI.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Pixels of bar per point of max value (100 -> 300px) */
	constexpr float PixelsPerPoint = 3.f;

	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor(0.f, 0.f, 0.f, 0.45f), 10.f);
		return &Brush;
	}

	/** dark copy of the bar paint behind, then (health) the yellow trail, then the fill, all cut at their value */
	TSharedRef<SWidget> MakeBar(TWeakObjectPtr<UStatsComponent> WeakStats, bool bHealth, float Height)
	{
		auto GetMax = [WeakStats, bHealth]() -> float
		{
			const UStatsComponent* Stats = WeakStats.Get();
			return Stats ? (bHealth ? Stats->GetMaxHealth() : Stats->GetMaxStamina()) : 100.f;
		};
		auto GetValue = [WeakStats, bHealth]() -> float
		{
			const UStatsComponent* Stats = WeakStats.Get();
			return Stats ? (bHealth ? Stats->GetHealth() : Stats->GetStamina()) : 0.f;
		};
		auto Fraction = [GetMax, GetValue]() { return GetMax() > 0.f ? GetValue() / GetMax() : 0.f; };
		auto FullWidth = [GetMax]() { return GetMax() * PixelsPerPoint; };

		// health only: the trail value (>= health) that lags behind after damage
		TSharedRef<FDelayedBarValue> Trail = MakeShared<FDelayedBarValue>();
		auto TrailFraction = [Trail, GetValue, GetMax]() { return GetMax() > 0.f ? Trail->Update(GetValue()) / GetMax() : 0.f; };

		const FString Fill = bHealth ? TEXT("BarHP") : TEXT("BarStamina");
		return SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left)
			[
				HandDrawnUI::BarFill(Fill, 1.f, TAttribute<float>::CreateLambda(FullWidth), Height, FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.6f)))
			]
			+ SOverlay::Slot().HAlign(HAlign_Left)
			[
				bHealth
				? HandDrawnUI::BarFill(TEXT("BarTrail"), TAttribute<float>::CreateLambda(TrailFraction), TAttribute<float>::CreateLambda(FullWidth), Height)
				: SNullWidget::NullWidget
			]
			+ SOverlay::Slot().HAlign(HAlign_Left)
			[
				HandDrawnUI::BarFill(Fill, TAttribute<float>::CreateLambda(Fraction), TAttribute<float>::CreateLambda(FullWidth), Height)
			];
	}

	/** framed bottle (full / empty), the count bottom-right, the key below */
	TSharedRef<SWidget> MakePotionSlot(TAttribute<int32> Count)
	{
		auto Empty = [Count]() { return Count.Get() <= 0; };
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBox)
					.Visibility_Lambda([Empty]() { return Empty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					[
						HandDrawnUI::Image(TEXT("Potion"), 96.f)
					]
				]
				+ SOverlay::Slot()
				[
					SNew(SBox)
					.Visibility_Lambda([Empty]() { return Empty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
					[
						HandDrawnUI::Image(TEXT("PotionEmpty"), 96.f)
					]
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Right)
				.VAlign(VAlign_Bottom)
				.Padding(FMargin(0.f, 0.f, -10.f, -4.f))
				[
					HandDrawnUI::Number(TAttribute<FString>::CreateLambda([Count]() { return FString::FromInt(Count.Get()); }), 30.f,
						TAttribute<FSlateColor>::CreateLambda([Empty]() { return FSlateColor(Empty() ? FLinearColor(0.85f, 0.25f, 0.2f) : FLinearColor::White); }))
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.f, 6.f, 0.f, 0.f)
			[
				HandDrawnUI::Image(TEXT("KeyR"), 24.f, FSlateColor(FLinearColor(1.f, 1.f, 1.f, 0.85f)))
			];
	}

	/** "[E] Rest" (hand-drawn key + word; unknown prompts fall back to text), collapsed while the prompt is empty */
	TSharedRef<SWidget> MakePrompt(TAttribute<FText> PromptText)
	{
		auto ImageName = [PromptText]() { return HandDrawnUI::PromptImage(PromptText.Get()); };
		const TArray<FString> Words = { TEXT("Rest"), TEXT("StandUp"), TEXT("Talk"), TEXT("Interact"), TEXT("BackToRealWorld") };

		TSharedRef<SOverlay> Word = SNew(SOverlay);
		for (const FString& W : Words)
		{
			Word->AddSlot().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.Visibility_Lambda([ImageName, W]() { return ImageName() == W ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					HandDrawnUI::Image(W, 34.f)
				]
			];
		}
		Word->AddSlot().VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Visibility_Lambda([ImageName]() { return ImageName().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Text(PromptText)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 17))
			.ColorAndOpacity(FLinearColor(0.97f, 0.94f, 0.86f))
			.ShadowOffset(FVector2D(1.f, 1.f))
		];

		return SNew(SBox)
			.Visibility_Lambda([PromptText]() { return PromptText.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(12.f, 6.f, 18.f, 6.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						HandDrawnUI::Image(TEXT("KeyE"), 40.f)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
					[
						Word
					]
				]
			];
	}

	/** "!! [E] !!" pulsing, collapsed unless bShow */
	TSharedRef<SWidget> MakeAlert(TAttribute<bool> bShow)
	{
		return SNew(SBox)
			.Visibility_Lambda([bShow]() { return bShow.Get() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			.RenderTransform_Lambda([]()
			{
				const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 14.f);
				return FSlateRenderTransform(1.f + 0.12f * Pulse);
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					HandDrawnUI::Image(TEXT("Bang"), 54.f)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f)
				[
					HandDrawnUI::Image(TEXT("KeyE"), 52.f, FSlateColor(FLinearColor(1.f, 0.55f, 0.5f)))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					HandDrawnUI::Image(TEXT("Bang"), 54.f)
				]
			];
	}
}

TSharedRef<SWidget> PlayerStatsOverlay::Create(UStatsComponent* Stats, TAttribute<int32> PotionCount, FLinearColor PotionColor,
	TAttribute<FText> SoulsText, TAttribute<FText> PromptText, FText PromptKey, TAttribute<bool> bShowAlert)
{
	TWeakObjectPtr<UStatsComponent> WeakStats(Stats);

	return SNew(SOverlay)
	.Visibility(EVisibility::HitTestInvisible)
	// bottom-right: souls (only the digits of SoulsText are drawn)
	+ SOverlay::Slot()
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Bottom)
	.Padding(FMargin(40.f, 40.f))
	[
		SNew(SBorder)
		.BorderImage(PanelBrush())
		.Padding(FMargin(14.f, 6.f, 18.f, 6.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				HandDrawnUI::Image(TEXT("Soul"), 34.f)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 0.f, 0.f)
			[
				HandDrawnUI::Number(TAttribute<FString>::CreateLambda([SoulsText]()
				{
					FString Digits;
					for (const TCHAR C : SoulsText.Get().ToString())
					{
						if (FChar::IsDigit(C))
						{
							Digits.AppendChar(C);
						}
					}
					return Digits;
				}), 30.f)
			]
		]
	]
	// bottom-left: potion slot
	+ SOverlay::Slot()
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Bottom)
	.Padding(FMargin(40.f, 40.f))
	[
		MakePotionSlot(PotionCount)
	]
	// bottom-centre: interaction prompt
	+ SOverlay::Slot()
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Bottom)
	.Padding(FMargin(0.f, 0.f, 0.f, 150.f))
	[
		MakePrompt(PromptText)
	]
	// above the prompt: mash-the-key alert (leech)
	+ SOverlay::Slot()
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Bottom)
	.Padding(FMargin(0.f, 0.f, 0.f, 215.f))
	[
		MakeAlert(bShowAlert)
	]
	// top-left: bars
	+ SOverlay::Slot()
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(FMargin(40.f, 40.f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.f, 0.f, 0.f, 4.f)
		[
			MakeBar(WeakStats, true, 24.f)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			MakeBar(WeakStats, false, 16.f)
		]
	];
}
