// Pause menu, see PauseMenuWidget.h. Built from the user's hand-drawn images (HandDrawnUI).

#include "PauseMenuWidget.h"
#include "GameOptions.h"
#include "HandDrawnUI.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"

namespace
{
	constexpr float ButtonHeight = 50.f;
	constexpr float LabelHeight = 30.f;
	constexpr float ValueHeight = 26.f;

	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor(0.f, 0.f, 0.f, 0.82f), 14.f);
		return &Brush;
	}

	/** hand-drawn bar + round handle */
	const FSliderStyle& SliderStyle()
	{
		static FSliderStyle Style = []()
		{
			FSliderStyle S = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
			if (const FSlateBrush* Bar = HandDrawnUI::Brush(TEXT("SliderBar")))
			{
				S.SetNormalBarImage(*Bar);
				S.SetHoveredBarImage(*Bar);
				S.SetDisabledBarImage(*Bar);
			}
			if (const FSlateBrush* Handle = HandDrawnUI::Brush(TEXT("SliderHandle")))
			{
				FSlateBrush Thumb = *Handle;
				Thumb.ImageSize = FVector2D(30.f, 30.f);
				S.SetNormalThumbImage(Thumb);
				S.SetHoveredThumbImage(Thumb);
				S.SetDisabledThumbImage(Thumb);
			}
			S.SetBarThickness(14.f);
			return S;
		}();
		return Style;
	}

	/** label image, slider, value in hand-drawn digits */
	TSharedRef<SWidget> SliderRow(const FString& LabelImage, TSharedRef<SSlider> Slider, TFunction<FString()> ValueText)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(240.f).HAlign(HAlign_Left)
				[
					HandDrawnUI::Image(LabelImage, LabelHeight)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(280.f).HeightOverride(34.f)
				[
					Slider
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(110.f).HAlign(HAlign_Left)
				[
					HandDrawnUI::Number(TAttribute<FString>::CreateLambda([ValueText]() { return ValueText(); }), ValueHeight)
				]
			];
	}

}

void SPauseMenu::Construct(const FArguments& InArgs)
{
	OnContinue = InArgs._OnContinue;
	OnToTitle = InArgs._OnToTitle;
	OnQuit = InArgs._OnQuit;
	World = InArgs._World;
	bSettingsOnly = InArgs._SettingsOnly;
	PendingUIScale = GameOptions::Get().UIScale;

	ChildSlot
	[
		SNew(SOverlay)
		// darkened game view
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(FMargin(56.f, 36.f))
			[
				SAssignNew(Pages, SWidgetSwitcher)
				+ SWidgetSwitcher::Slot()[MakeMainPage()]
				+ SWidgetSwitcher::Slot()[MakeSettingsPage()]
			]
		]
	];
	if (bSettingsOnly)
	{
		Pages->SetActiveWidgetIndex(1);
	}
}

TSharedRef<SWidget> SPauseMenu::MakeMainPage()
{
	auto Button = [](const TCHAR* Image, TFunction<void()> Fn)
	{
		return HandDrawnUI::Button(Image, ButtonHeight, true, Fn);
	};
	return SNew(SVerticalBox)
		// game logo as the header
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)
		[
			HandDrawnUI::Image(TEXT("Logo"), 70.f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
		[
			Button(TEXT("Continue"), [this]() { OnContinue.ExecuteIfBound(); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
		[
			Button(TEXT("Setting"), [this]() { ShowPage(1); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
		[
			Button(TEXT("ToTitle"), [this]() { OnToTitle.ExecuteIfBound(); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
		[
			Button(TEXT("QuitGame"), [this]() { OnQuit.ExecuteIfBound(); })
		];
}

TSharedRef<SWidget> SPauseMenu::MakeSettingsPage()
{
	using namespace GameOptions;

	TSharedRef<SSlider> ScaleSlider = SNew(SSlider)
		.Style(&SliderStyle())
		.MinValue(MinUIScale).MaxValue(MaxUIScale).StepSize(0.05f)
		.SliderBarColor(FLinearColor::White)
		.SliderHandleColor(FLinearColor::White)
		.Value_Lambda([this]() { return PendingUIScale; })
		.OnMouseCaptureBegin_Lambda([this]() { bDraggingScale = true; })
		.OnMouseCaptureEnd_Lambda([this]()
		{
			bDraggingScale = false;
			Get().UIScale = PendingUIScale; ApplyUIScale(); Save();
		})
		.OnValueChanged_Lambda([this](float V)
		{
			PendingUIScale = V;
			if (!bDraggingScale)	// keyboard / gamepad: apply at once
			{
				Get().UIScale = V; ApplyUIScale(); Save();
			}
		});

	TSharedRef<SSlider> VolumeSlider = SNew(SSlider)
		.Style(&SliderStyle())
		.MinValue(0.f).MaxValue(1.f).StepSize(0.01f)
		.SliderBarColor(FLinearColor::White)
		.SliderHandleColor(FLinearColor::White)
		.Value_Lambda([]() { return Get().MasterVolume; })
		.OnValueChanged_Lambda([this](float V) { Get().MasterVolume = V; ApplyVolume(World.Get()); })
		.OnMouseCaptureEnd_Lambda([]() { Save(); });

	TSharedRef<SSlider> SensSlider = SNew(SSlider)
		.Style(&SliderStyle())
		.MinValue(0.2f).MaxValue(3.f).StepSize(0.05f)
		.SliderBarColor(FLinearColor::White)
		.SliderHandleColor(FLinearColor::White)
		.Value_Lambda([]() { return Get().MouseSensitivity; })
		.OnValueChanged_Lambda([](float V) { Get().MouseSensitivity = V; })
		.OnMouseCaptureEnd_Lambda([]() { Save(); });

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)
		[
			HandDrawnUI::Image(TEXT("Setting"), 54.f)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f)
		[
			SliderRow(TEXT("UIScale"), ScaleSlider, [this]() { return FString::Printf(TEXT("x%.2f"), PendingUIScale); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f)
		[
			SliderRow(TEXT("MasterVolume"), VolumeSlider, []() { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Get().MasterVolume * 100.f)); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f)
		[
			SliderRow(TEXT("MouseSensitivity"), SensSlider, []() { return FString::Printf(TEXT("x%.2f"), Get().MouseSensitivity); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 28.f, 0.f, 0.f)
		[
			HandDrawnUI::Button(TEXT("Back"), 46.f, true, [this]() { ShowPage(0); })
		];
}

void SPauseMenu::ShowPage(int32 Index)
{
	if (bSettingsOnly && Index == 0)
	{
		GameOptions::Save();
		OnContinue.ExecuteIfBound();
		return;
	}
	if (Pages.IsValid())
	{
		Pages->SetActiveWidgetIndex(Index);
	}
	GameOptions::Save();
	FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
}

FReply SPauseMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_Special_Right)
	{
		if (Pages.IsValid() && Pages->GetActiveWidgetIndex() != 0)
		{
			ShowPage(0);
		}
		else
		{
			OnContinue.ExecuteIfBound();
		}
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}
