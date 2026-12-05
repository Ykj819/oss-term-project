// Level-up menu (Slate, the user's hand-drawn images via HandDrawnUI). Opened by talking to the FireGirl.

#include "LevelUpMenuWidget.h"
#include "Oss_TermProjectCharacter.h"
#include "StatsComponent.h"
#include "HandDrawnUI.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"

namespace
{
	using FWeakChar = TWeakObjectPtr<AOss_TermProjectCharacter>;

	constexpr float LabelHeight = 30.f;
	constexpr float NumberHeight = 28.f;
	constexpr float EffectHeight = 22.f;
	const FLinearColor Dim(0.7f, 0.7f, 0.7f);

	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor(0.f, 0.f, 0.f, 0.82f), 14.f);
		return &Brush;
	}

	/** number read live from the character */
	TAttribute<FString> Live(FWeakChar WeakChar, TFunction<FString(AOss_TermProjectCharacter*)> Getter)
	{
		return TAttribute<FString>::CreateLambda([WeakChar, Getter]() { return WeakChar.IsValid() ? Getter(WeakChar.Get()) : FString(); });
	}

	/** "<label>   <number>" (Level / Soul / Cost) */
	TSharedRef<SWidget> InfoRow(const TCHAR* Label, TAttribute<FString> Value)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150.f).HAlign(HAlign_Left)
				[
					HandDrawnUI::Image(Label, LabelHeight)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				HandDrawnUI::Number(Value, NumberHeight)
			];
	}

	/** "VIGOR   3   MAX HP 120   [+]" */
	TSharedRef<SWidget> MakeStatRow(FWeakChar WeakChar, ELevelStat Stat)
	{
		const TCHAR* Name = Stat == ELevelStat::Vigor ? TEXT("Vigor") : Stat == ELevelStat::Endurance ? TEXT("Endurance") : TEXT("Strength");
		const TCHAR* Effect = Stat == ELevelStat::Vigor ? TEXT("MaxHP") : Stat == ELevelStat::Endurance ? TEXT("MaxStamina") : TEXT("Damage");
		auto EffectValue = [Stat](AOss_TermProjectCharacter* Char) -> FString
		{
			if (!Char->GetStats())
			{
				return FString();
			}
			switch (Stat)
			{
			case ELevelStat::Vigor:		return FString::FromInt(FMath::RoundToInt(Char->GetStats()->GetMaxHealth()));
			case ELevelStat::Endurance:	return FString::FromInt(FMath::RoundToInt(Char->GetStats()->GetMaxStamina()));
			case ELevelStat::Strength:	return FString::Printf(TEXT("x%.1f"), Char->GetDamageMultiplier());
			default:					return FString();
			}
		};

		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(180.f).HAlign(HAlign_Left)
				[
					HandDrawnUI::Image(Name, LabelHeight)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(70.f).HAlign(HAlign_Left)
				[
					HandDrawnUI::Number(Live(WeakChar, [Stat](AOss_TermProjectCharacter* C) { return FString::FromInt(C->GetStatLevel(Stat)); }), NumberHeight)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(270.f).HAlign(HAlign_Left)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						HandDrawnUI::Image(Effect, EffectHeight, FSlateColor(Dim))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
					[
						HandDrawnUI::Number(Live(WeakChar, EffectValue), EffectHeight, FSlateColor(Dim))
					]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				HandDrawnUI::Button(TEXT("Plus"), 32.f,
					TAttribute<bool>::CreateLambda([WeakChar]() { return WeakChar.IsValid() && WeakChar->GetSouls() >= WeakChar->GetLevelUpCost(); }),
					[WeakChar, Stat]()
					{
						if (WeakChar.IsValid())
						{
							WeakChar->LevelUp(Stat);
						}
					})
			];
	}
}

TSharedRef<SWidget> LevelUpMenuWidget::Create(AOss_TermProjectCharacter* Character)
{
	FWeakChar WeakChar(Character);

	return SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(FMargin(40.f, 30.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 22.f)
				[
					HandDrawnUI::Image(TEXT("LevelUp"), 52.f)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
				[
					InfoRow(TEXT("Level"), Live(WeakChar, [](AOss_TermProjectCharacter* C) { return FString::FromInt(C->GetPlayerLevel()); }))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
				[
					InfoRow(TEXT("Soul"), Live(WeakChar, [](AOss_TermProjectCharacter* C) { return FString::FromInt(C->GetSouls()); }))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 22.f)
				[
					InfoRow(TEXT("Cost"), Live(WeakChar, [](AOss_TermProjectCharacter* C) { return FString::FromInt(C->GetLevelUpCost()); }))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
				[
					MakeStatRow(WeakChar, ELevelStat::Vigor)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
				[
					MakeStatRow(WeakChar, ELevelStat::Endurance)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
				[
					MakeStatRow(WeakChar, ELevelStat::Strength)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						HandDrawnUI::Button(TEXT("Close"), 40.f, true, [WeakChar]()
						{
							if (WeakChar.IsValid())
							{
								WeakChar->CloseLevelUpMenu();
							}
						})
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
					[
						HandDrawnUI::Image(TEXT("KeyE"), 32.f, FSlateColor(Dim))
					]
				]
			]
		];
}
