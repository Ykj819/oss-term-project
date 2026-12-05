// Screen-space enemy health bars, see EnemyHealthBars.h

#include "EnemyHealthBars.h"
#include "EnemyCharacter.h"
#include "DelayedBarValue.h"
#include "HandDrawnUI.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	constexpr float MaxDistance = 4000.f;
	/** bar height / width on screen (the paint image is ~10:1) */
	constexpr float Aspect = 0.11f;

	class SEnemyHealthBars : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SEnemyHealthBars) {}
			SLATE_ARGUMENT(TWeakObjectPtr<UWorld>, World)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			World = InArgs._World;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
		virtual bool ComputeVolatility() const override { return true; }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			UWorld* W = World.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			UGameViewportClient* Viewport = W ? W->GetGameViewport() : nullptr;
			const FSlateBrush* Fill = HandDrawnUI::Brush(TEXT("BarHP"));
			const FSlateBrush* TrailBrush = HandDrawnUI::Brush(TEXT("BarTrail"));
			if (!PC || !PC->PlayerCameraManager || !Viewport || !Fill)
			{
				return LayerId;
			}
			FVector2D ViewportSize;
			Viewport->GetViewportSize(ViewportSize);
			if (ViewportSize.X <= 0.f)
			{
				return LayerId;
			}
			const float ToLocal = Geometry.GetLocalSize().X / ViewportSize.X;
			const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
			const FVector CamRight = PC->PlayerCameraManager->GetCameraRotation().Quaternion().GetRightVector();
			const float Tint = InWidgetStyle.GetColorAndOpacityTint().A;

			// forget enemies that are gone
			for (auto It = Trails.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid())
				{
					It.RemoveCurrent();
				}
			}

			for (TActorIterator<AEnemyCharacter> It(W); It; ++It)
			{
				AEnemyCharacter* Enemy = *It;
				FVector Center;
				float WorldWidth = 0.f;
				float Fraction = 0.f;
				if (!Enemy->GetHealthBarInfo(Center, WorldWidth, Fraction))
				{
					Trails.Remove(Enemy);
					continue;
				}
				if (FVector::DistSquared(CamLoc, Center) > FMath::Square(MaxDistance))
				{
					continue;
				}
				// hidden behind level geometry
				FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyHealthBar), false, Enemy);
				Params.AddIgnoredActor(PC->GetPawn());
				if (W->LineTraceTestByChannel(CamLoc, Center, ECC_Visibility, Params))
				{
					continue;
				}

				FVector2D Left, Right;
				if (!UGameplayStatics::ProjectWorldToScreen(PC, Center - CamRight * WorldWidth * 0.5f, Left, true)
					|| !UGameplayStatics::ProjectWorldToScreen(PC, Center + CamRight * WorldWidth * 0.5f, Right, true))
				{
					continue;
				}
				const FVector2f P0 = FVector2f(Left * ToLocal);
				const FVector2f P1 = FVector2f(Right * ToLocal);
				const float Width = FVector2f::Distance(P0, P1);
				if (Width < 6.f)
				{
					continue;
				}
				const float Height = FMath::Max(Width * Aspect, 5.f);
				const FVector2f TopLeft((P0.X + P1.X) * 0.5f - Width * 0.5f, (P0.Y + P1.Y) * 0.5f - Height * 0.5f);

				FDelayedBarValue& Trail = Trails.FindOrAdd(Enemy);
				Trail.MinRate = 0.06f;	// fractions / s
				const float TrailFraction = Trail.Update(Fraction);

				const FPaintGeometry Bar = Geometry.ToPaintGeometry(FVector2f(Width, Height), FSlateLayoutTransform(TopLeft));
				FSlateDrawElement::MakeBox(Out, LayerId, Bar, Fill, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f * Tint));
				if (TrailBrush)
				{
					DrawCut(Geometry, Out, LayerId + 1, Bar, TopLeft, Width * TrailFraction, Height, TrailBrush, Tint);
				}
				DrawCut(Geometry, Out, LayerId + 2, Bar, TopLeft, Width * Fraction, Height, Fill, Tint);
			}
			return LayerId + 2;
		}

	private:
		/** the full bar image clipped to its left CutWidth (the paint is cut, not squeezed) */
		static void DrawCut(const FGeometry& Geometry, FSlateWindowElementList& Out, int32 Layer, const FPaintGeometry& Bar,
			const FVector2f& TopLeft, float CutWidth, float Height, const FSlateBrush* Brush, float Tint)
		{
			if (CutWidth <= 0.5f)
			{
				return;
			}
			const FVector2f A = FVector2f(Geometry.LocalToAbsolute(FVector2D(TopLeft)));
			const FVector2f B = FVector2f(Geometry.LocalToAbsolute(FVector2D(TopLeft + FVector2f(CutWidth, Height))));
			Out.PushClip(FSlateClippingZone(FSlateRect(A.X, A.Y, B.X, B.Y)));
			FSlateDrawElement::MakeBox(Out, Layer, Bar, Brush, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Tint));
			Out.PopClip();
		}

		TWeakObjectPtr<UWorld> World;
		mutable TMap<TWeakObjectPtr<const AActor>, FDelayedBarValue> Trails;
	};
}

TSharedRef<SWidget> EnemyHealthBars::Create(UWorld* World)
{
	return SNew(SEnemyHealthBars).World(World);
}
