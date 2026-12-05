// Hand-drawn UI pieces, see HandDrawnUI.h

#include "HandDrawnUI.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"

namespace
{
	struct FHandImage
	{
		TStrongObjectPtr<UTexture2D> Texture;
		FSlateBrush Brush;
		FVector2D Size = FVector2D::ZeroVector;
	};

	const FHandImage* Find(const FString& Name)
	{
		static TMap<FString, TUniquePtr<FHandImage>> Cache;
		if (const TUniquePtr<FHandImage>* Found = Cache.Find(Name))
		{
			return Found->Get();
		}
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/HandDrawn/T_HD_%s.T_HD_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Tex)
		{
			Tex = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Title/T_Title_%s.T_Title_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		TUniquePtr<FHandImage> Img;
		if (Tex)
		{
			Img = MakeUnique<FHandImage>();
			Img->Texture.Reset(Tex);
			// the imported size: in the editor the texture may still be compiling and report a placeholder size
			const FIntPoint Imported = Tex->GetImportedSize();
			Img->Size = Imported.X > 0 ? FVector2D(Imported) : FVector2D(Tex->GetSizeX(), Tex->GetSizeY());
			Img->Brush.SetResourceObject(Tex);
			Img->Brush.ImageSize = Img->Size;
			Img->Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("HandDrawnUI: no image '%s'"), *Name);
		}
		const FHandImage* Result = Img.Get();
		Cache.Add(Name, MoveTemp(Img));
		return Result;
	}

	float Aspect(const FString& Name)
	{
		const FVector2D S = HandDrawnUI::Size(Name);
		return S.Y > 0.f ? S.X / S.Y : 1.f;
	}

	/** glyph line, laid out from the images' aspects */
	class SHandNumber : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SHandNumber) : _Tint(FSlateColor(FLinearColor::White)), _Height(24.f) {}
			SLATE_ATTRIBUTE(FString, Text)
			SLATE_ATTRIBUTE(FSlateColor, Tint)
			SLATE_ARGUMENT(float, Height)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Text = InArgs._Text;
			Tint = InArgs._Tint;
			Height = InArgs._Height;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			TArray<FGlyph> Glyphs;
			return FVector2D(Layout(Glyphs), Height);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			TArray<FGlyph> Glyphs;
			Layout(Glyphs);
			const FLinearColor Color = Tint.Get().GetColor(InWidgetStyle) * InWidgetStyle.GetColorAndOpacityTint();
			for (const FGlyph& G : Glyphs)
			{
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(G.Size, FSlateLayoutTransform(G.Pos)), G.Brush, ESlateDrawEffect::None, Color);
			}
			return LayerId;
		}

		virtual bool ComputeVolatility() const override { return true; }

	private:
		struct FGlyph
		{
			const FSlateBrush* Brush = nullptr;
			FVector2f Pos;
			FVector2f Size;
		};

		/** fills Glyphs, returns the line width */
		float Layout(TArray<FGlyph>& Glyphs) const
		{
			const FString S = Text.Get();
			const float H = Height;
			const float Gap = 0.04f * H;
			float X = 0.f;
			for (const TCHAR C : S)
			{
				FString Name;
				float Scale = 1.f;		// glyph height / line height
				float Bottom = 1.f;		// glyph bottom / line height
				if (C >= TEXT('0') && C <= TEXT('9')) { Name = FString::Printf(TEXT("D%c"), C); }
				else if (C == TEXT('.')) { Name = TEXT("Dot"); Scale = 0.22f; }
				else if (C == TEXT('%')) { Name = TEXT("Percent"); Scale = 0.9f; }
				else if (C == TEXT('+')) { Name = TEXT("Plus"); Scale = 0.62f; Bottom = 0.82f; }
				else if (C == TEXT('x') || C == TEXT('X')) { Name = TEXT("X"); Scale = 0.58f; }
				else if (C == TEXT('/')) { Name = TEXT("Slash"); }
				else if (C == TEXT(' ')) { X += 0.35f * H; continue; }
				else { continue; }

				const FSlateBrush* Brush = HandDrawnUI::Brush(Name);
				if (!Brush)
				{
					continue;
				}
				const float GH = H * Scale;
				const float GW = GH * Aspect(Name);
				Glyphs.Add({ Brush, FVector2f(X, Bottom * H - GH), FVector2f(GW, GH) });
				X += GW + Gap;
			}
			return FMath::Max(X - Gap, 0.f);
		}

		TAttribute<FString> Text;
		TAttribute<FSlateColor> Tint;
		float Height = 24.f;
	};

	const FButtonStyle& InvisibleButtonStyle()
	{
		static FButtonStyle Style = []()
		{
			FButtonStyle S;
			S.SetNormal(FSlateNoResource());
			S.SetHovered(FSlateNoResource());
			S.SetPressed(FSlateNoResource());
			S.SetDisabled(FSlateNoResource());
			S.SetNormalPadding(FMargin(0.f));
			S.SetPressedPadding(FMargin(0.f));
			return S;
		}();
		return Style;
	}

	/** eased 0..1 hover amount on real time (menus run while the game is paused) */
	struct FHoverAnim
	{
		float Value = 0.f;
		double Last = 0.0;

		float Step(bool bTarget)
		{
			const double Now = FPlatformTime::Seconds();
			const float Dt = Last > 0.0 ? FMath::Min(static_cast<float>(Now - Last), 0.1f) : 0.f;
			Last = Now;
			Value = FMath::FInterpTo(Value, bTarget ? 1.f : 0.f, Dt, 14.f);
			return Value;
		}
	};
}

const FSlateBrush* HandDrawnUI::Brush(const FString& Name)
{
	const FHandImage* Img = Find(Name);
	return Img ? &Img->Brush : nullptr;
}

FVector2D HandDrawnUI::Size(const FString& Name)
{
	const FHandImage* Img = Find(Name);
	return Img ? Img->Size : FVector2D::ZeroVector;
}

TSharedRef<SWidget> HandDrawnUI::Image(const FString& Name, float Height, TAttribute<FSlateColor> Tint)
{
	const FSlateBrush* B = Brush(Name);
	if (!B)
	{
		return SNew(SBox);
	}
	return SNew(SBox)
		.WidthOverride(Height * Aspect(Name))
		.HeightOverride(Height)
		[
			SNew(SImage).Image(B).ColorAndOpacity(Tint)
		];
}

TSharedRef<SWidget> HandDrawnUI::Number(TAttribute<FString> Text, float Height, TAttribute<FSlateColor> Tint)
{
	return SNew(SHandNumber).Text(Text).Tint(Tint).Height(Height);
}

TSharedRef<SWidget> HandDrawnUI::BarFill(const FString& Name, TAttribute<float> Fraction, TAttribute<float> FullWidth, float Height,
	TAttribute<FSlateColor> Tint)
{
	const FSlateBrush* Base = Brush(Name);
	if (!Base)
	{
		return SNew(SBox);
	}
	// own copy: its UV region follows the fraction, so the paint is cut (not squeezed)
	TSharedRef<FSlateBrush> Cut = MakeShared<FSlateBrush>(*Base);
	auto F = [Fraction]() { return FMath::Clamp(Fraction.Get(), 0.f, 1.f); };
	return SNew(SBox)
		.WidthOverride_Lambda([F, FullWidth]() { return FOptionalSize(FullWidth.Get() * F()); })
		.HeightOverride(Height)
		[
			SNew(SImage)
			.ColorAndOpacity(Tint)
			.Image_Lambda([Cut, F]()
			{
				Cut->SetUVRegion(FBox2f(FVector2f(0.f, 0.f), FVector2f(FMath::Max(F(), 0.001f), 1.f)));
				return &Cut.Get();
			})
		];
}

TSharedRef<SWidget> HandDrawnUI::Button(const FString& Name, float Height, TAttribute<bool> bEnabled, TFunction<void()> OnClick)
{
	const FSlateBrush* B = Brush(Name);
	TSharedRef<FHoverAnim> Anim = MakeShared<FHoverAnim>();
	TSharedPtr<SButton> ButtonWidget;
	TSharedRef<SWidget> Result = SNew(SBox)
		.WidthOverride(Height * Aspect(Name))
		.HeightOverride(Height)
		[
			SAssignNew(ButtonWidget, SButton)
			.ButtonStyle(&InvisibleButtonStyle())
			.IsEnabled(bEnabled)
			.ContentPadding(FMargin(0.f))
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			.OnClicked_Lambda([OnClick]()
			{
				OnClick();
				return FReply::Handled();
			})
		];

	TWeakPtr<SButton> WeakButton = ButtonWidget;
	ButtonWidget->SetContent(
		SNew(SImage)
		.Image(B)
		.ColorAndOpacity_Lambda([WeakButton, Anim]()
		{
			TSharedPtr<SButton> Btn = WeakButton.Pin();
			if (!Btn.IsValid() || !Btn->IsEnabled())
			{
				Anim->Step(false);
				return FSlateColor(FLinearColor(0.45f, 0.45f, 0.45f, 0.22f));
			}
			const float H = Anim->Step(Btn->IsHovered() || Btn->HasKeyboardFocus());
			return FSlateColor(FLinearColor(1.f, 1.f, 1.f, FMath::Lerp(0.72f, 1.f, H)));
		})
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		.RenderTransform_Lambda([Anim]()
		{
			// the colour (evaluated first) advanced the animation this frame
			return FSlateRenderTransform(1.f + 0.08f * Anim->Value);
		}));
	return Result;
}

FString HandDrawnUI::PromptImage(const FText& Prompt)
{
	const FString S = Prompt.ToString().TrimStartAndEnd();
	if (S.Equals(TEXT("Rest"), ESearchCase::IgnoreCase)) { return TEXT("Rest"); }
	if (S.Equals(TEXT("Stand up"), ESearchCase::IgnoreCase)) { return TEXT("StandUp"); }
	if (S.Equals(TEXT("Talk"), ESearchCase::IgnoreCase)) { return TEXT("Talk"); }
	if (S.Equals(TEXT("Interact"), ESearchCase::IgnoreCase)) { return TEXT("Interact"); }
	if (S.Equals(TEXT("Back to real world"), ESearchCase::IgnoreCase)) { return TEXT("BackToRealWorld"); }
	return FString();
}

FString HandDrawnUI::BossNameImage(const FText& Name)
{
	const FString S = Name.ToString();
	if (S.Contains(TEXT("Fishman"))) { return TEXT("BossFishman"); }
	if (S.Contains(TEXT("Wolf"))) { return TEXT("BossWolf"); }
	if (S.Contains(TEXT("Crimson Grove"))) { return TEXT("BossTree"); }
	if (S.Contains(TEXT("Painter"))) { return TEXT("BossPainter"); }
	return FString();
}
