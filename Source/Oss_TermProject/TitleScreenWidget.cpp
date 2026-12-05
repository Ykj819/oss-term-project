// Title screen, see TitleScreenWidget.h

#include "TitleScreenWidget.h"
#include "Oss_TermProjectCharacter.h"
#include "PauseMenuWidget.h"
#include "HandDrawnUI.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	using FWeakChar = TWeakObjectPtr<AOss_TermProjectCharacter>;

	/** on-screen size of the button images relative to their texture size (the logo has its own width) */
	constexpr float ButtonImageScale = 0.36f;
	constexpr float LogoWidth = 680.f;

	TSharedRef<SWidget> ImageButton(const TCHAR* Name, bool bEnabled, TFunction<void()> OnClick)
	{
		return HandDrawnUI::Button(Name, HandDrawnUI::Size(Name).Y * ButtonImageScale, bEnabled, OnClick);
	}

	/** plain text button: grey, white when hovered */
	TSharedRef<SWidget> TextButton(const FString& Label, TFunction<void()> OnClick)
	{
		static const FButtonStyle Invisible = FButtonStyle()
			.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
			.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
		TSharedPtr<SButton> Button;
		SAssignNew(Button, SButton)
			.ButtonStyle(&Invisible)
			.ContentPadding(FMargin(24.f, 6.f))
			.OnClicked_Lambda([OnClick]()
			{
				OnClick();
				return FReply::Handled();
			});
		TWeakPtr<SButton> Weak = Button;
		Button->SetContent(SNew(STextBlock)
			.Text(FText::FromString(Label))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
			.ColorAndOpacity_Lambda([Weak]()
			{
				const TSharedPtr<SButton> B = Weak.Pin();
				return FSlateColor(B.IsValid() && (B->IsHovered() || B->HasKeyboardFocus()) ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f));
			}));
		return Button.ToSharedRef();
	}

	TSharedRef<STextBlock> SmallText(const FString& Text, int32 Size, const FLinearColor& Color)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(Text))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size))
			.ColorAndOpacity(Color);
	}
}

TSharedRef<SWidget> TitleScreenWidget::Create(AOss_TermProjectCharacter* Character, bool bHasSave)
{
	FWeakChar WeakChar(Character);
	TWeakObjectPtr<UWorld> WeakWorld(Character ? Character->GetWorld() : nullptr);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FVector2D LogoPixels = HandDrawnUI::Size(TEXT("Logo"));
	const FVector2D LogoSize = LogoPixels.X > 0.f ? FVector2D(LogoWidth, LogoWidth * LogoPixels.Y / LogoPixels.X) : FVector2D(LogoWidth, 130.f);
	const double Start = FPlatformTime::Seconds();

	// SETTING opens the pause menu's settings page on top of the title
	TSharedRef<SBox> SettingsHolder = SNew(SBox);
	TWeakPtr<SBox> WeakHolder = SettingsHolder;
	auto OpenSettings = [WeakHolder, WeakWorld]()
	{
		TSharedPtr<SBox> Holder = WeakHolder.Pin();
		if (!Holder.IsValid())
		{
			return;
		}
		TSharedRef<SPauseMenu> Settings = SNew(SPauseMenu)
			.SettingsOnly(true)
			.World(WeakWorld)
			.OnContinue_Lambda([WeakHolder]()
			{
				if (TSharedPtr<SBox> H = WeakHolder.Pin())
				{
					H->SetContent(SNullWidget::NullWidget);
				}
			});
		Holder->SetContent(Settings);
		FSlateApplication::Get().SetKeyboardFocus(Settings);
	};

	// NEW GAME with a save: plain-text confirmation first
	auto CloseDialog = [WeakHolder]()
	{
		if (TSharedPtr<SBox> H = WeakHolder.Pin())
		{
			H->SetContent(SNullWidget::NullWidget);
		}
	};
	auto NewGame = [WeakChar, WeakHolder, bHasSave, CloseDialog, White]()
	{
		TSharedPtr<SBox> Holder = WeakHolder.Pin();
		if (!bHasSave || !Holder.IsValid())
		{
			if (WeakChar.IsValid())
			{
				WeakChar->StartNewGame();
			}
			return;
		}
		Holder->SetContent(
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(White).ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f))
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 28.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("Your save will be deleted")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 28))
					.ColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.92f))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(20.f, 0.f)
					[
						TextButton(TEXT("YES"), [WeakChar]()
						{
							if (WeakChar.IsValid())
							{
								WeakChar->StartNewGame();
							}
						})
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(20.f, 0.f)
					[
						TextButton(TEXT("NO"), CloseDialog)
					]
				]
			]);
	};

	return SNew(SOverlay)
		// plain black background
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(White).ColorAndOpacity(FLinearColor::Black)
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
			.Padding(0.f)
			.ColorAndOpacity_Lambda([Start]()
			{
				// fade in on show
				const float T = FMath::Clamp(static_cast<float>(FPlatformTime::Seconds() - Start) / 1.2f, 0.f, 1.f);
				return FLinearColor(1.f, 1.f, 1.f, T * T * (3.f - 2.f * T));
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 70.f)
				[
					SNew(SBox).WidthOverride(LogoSize.X).HeightOverride(LogoSize.Y)
					[
						SNew(SImage).Image(HandDrawnUI::Brush(TEXT("Logo")))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
				[
					ImageButton(TEXT("NewGame"), true, NewGame)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
				[
					ImageButton(TEXT("Continue"), bHasSave, [WeakChar]()
					{
						if (WeakChar.IsValid())
						{
							WeakChar->CloseTitleScreen();
						}
					})
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
				[
					ImageButton(TEXT("Setting"), true, OpenSettings)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
				[
					ImageButton(TEXT("QuitGame"), true, [WeakChar]()
					{
						if (WeakChar.IsValid())
						{
							WeakChar->QuitFromTitle();
						}
					})
				]
			]
		]
		// version, top right
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(0.f, 18.f, 24.f, 0.f)
		[
			SmallText(TEXT("Ver: 1.0.0"), 11, FLinearColor(0.5f, 0.5f, 0.5f))
		]
		// credit, bottom right
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(0.f, 0.f, 24.f, 18.f)
		[
			SmallText(TEXT("SEOULTECH 23101197 \uC720\uACBD\uC900"), 15, FLinearColor(0.78f, 0.78f, 0.78f))
		]
		+ SOverlay::Slot()
		[
			SettingsHolder
		];
}
