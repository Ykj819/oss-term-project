// Full-width screen banners (see HUDBanner.h)

#include "HUDBanner.h"
#include "HandDrawnUI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TWeakPtr<SWidget> GCurrentBanner;
	TWeakObjectPtr<UGameViewportClient> GCurrentViewport;

	void RemoveCurrent()
	{
		TSharedPtr<SWidget> Old = GCurrentBanner.Pin();
		if (Old.IsValid() && GCurrentViewport.IsValid())
		{
			GCurrentViewport->RemoveViewportWidgetContent(Old.ToSharedRef());
		}
		GCurrentBanner.Reset();
		GCurrentViewport.Reset();
	}

	float Ease(float X)
	{
		X = FMath::Clamp(X, 0.f, 1.f);
		return X * X * (3.f - 2.f * X);
	}

	/** dark band + MakeContent(Alpha) in the middle; everything fades with Alpha, the content slowly zooms */
	void ShowBanner(const UObject* WorldContext, float Duration, TFunction<TSharedRef<SWidget>(TFunction<float()>)> MakeContent)
	{
		UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
		UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		if (!Viewport)
		{
			return;
		}
		RemoveCurrent();

		const double Start = FPlatformTime::Seconds();
		Duration = FMath::Max(Duration, 1.f);
		const float FadeIn = 0.9f;
		const float FadeOut = FMath::Min(1.0f, Duration * 0.3f);

		// 0 -> 1 -> 0 over the banner's life
		TFunction<float()> Alpha = [Start, Duration, FadeIn, FadeOut]() -> float
		{
			const float T = static_cast<float>(FPlatformTime::Seconds() - Start);
			return Ease(T / FadeIn) * Ease((Duration - T) / FadeOut);
		};

		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

		// band: soft edges (thin strips fading out above and below the solid middle)
		auto Strip = [White, Alpha](float Height, float Opacity) -> TSharedRef<SWidget>
		{
			return SNew(SBox).HeightOverride(Height)
				[
					SNew(SImage).Image(White)
					.ColorAndOpacity_Lambda([Alpha, Opacity]() { return FLinearColor(0.f, 0.f, 0.f, Opacity * Alpha()); })
				];
		};

		TSharedRef<SWidget> Content = MakeContent(Alpha);
		Content->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Content->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([Start, Duration]()
		{
			// slow zoom toward the viewer
			const float T = FMath::Clamp(static_cast<float>(FPlatformTime::Seconds() - Start) / Duration, 0.f, 1.f);
			return TOptional<FSlateRenderTransform>(FSlateRenderTransform(1.f + 0.08f * T));
		}));

		TSharedRef<SWidget> Banner = SNew(SOverlay)
			.Visibility(EVisibility::HitTestInvisible)
			+ SOverlay::Slot()
			.VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Strip(14.f, 0.15f)]
				+ SVerticalBox::Slot().AutoHeight()[Strip(14.f, 0.35f)]
				+ SVerticalBox::Slot().AutoHeight()[Strip(130.f, 0.62f)]
				+ SVerticalBox::Slot().AutoHeight()[Strip(14.f, 0.35f)]
				+ SVerticalBox::Slot().AutoHeight()[Strip(14.f, 0.15f)]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				Content
			];

		Viewport->AddViewportWidgetContent(Banner, 50);
		GCurrentBanner = Banner;
		GCurrentViewport = Viewport;

		TWeakPtr<SWidget> WeakBanner = Banner;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakBanner](float)
		{
			if (GCurrentBanner == WeakBanner)
			{
				RemoveCurrent();
			}
			return false;
		}), Duration);
	}
}

void HUDBanner::Show(const UObject* WorldContext, const FText& Text, const FLinearColor& Color, float Duration)
{
	ShowBanner(WorldContext, Duration, [Text, Color](TFunction<float()> Alpha)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 54);
		Font.LetterSpacing = 180;
		return StaticCastSharedRef<SWidget>(SNew(STextBlock)
			.Text(Text)
			.Font(Font)
			.ColorAndOpacity_Lambda([Color, Alpha]() { return FSlateColor(FLinearColor(Color.R, Color.G, Color.B, Color.A * Alpha())); })
			.ShadowOffset(FVector2D(2.f, 2.f))
			.ShadowColorAndOpacity_Lambda([Alpha]() { return FLinearColor(0.f, 0.f, 0.f, 0.8f * Alpha()); }));
	});
}

void HUDBanner::ShowDeath(const UObject* WorldContext, float Duration)
{
	ShowImage(WorldContext, TEXT("YouDied"), 120.f, NSLOCTEXT("HUDBanner", "YouDied", "YOU DIED"), FLinearColor(0.62f, 0.04f, 0.03f), Duration);
}

void HUDBanner::ShowBossFelled(const UObject* WorldContext, float Duration)
{
	ShowImage(WorldContext, TEXT("EnemyFelled"), 90.f, NSLOCTEXT("HUDBanner", "EnemyFelled", "GREAT ENEMY FELLED"), FLinearColor(1.f, 0.78f, 0.32f), Duration);
}

void HUDBanner::ShowImage(const UObject* WorldContext, const FString& Image, float Height, const FText& Fallback, const FLinearColor& Color, float Duration)
{
	if (!HandDrawnUI::Brush(Image))
	{
		Show(WorldContext, Fallback, Color, Duration);
		return;
	}
	ShowBanner(WorldContext, Duration, [Image, Height](TFunction<float()> Alpha)
	{
		return HandDrawnUI::Image(Image, Height, TAttribute<FSlateColor>::CreateLambda([Alpha]()
		{
			return FSlateColor(FLinearColor(1.f, 1.f, 1.f, Alpha()));
		}));
	});
}