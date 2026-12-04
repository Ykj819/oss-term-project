// Player combat feedback, see CombatFXComponent.h

#include "CombatFXComponent.h"
#include "MeleeHitComponent.h"
#include "MotionTrailComponent.h"
#include "EnemyShield.h"
#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Images/SImage.h"

UCombatFXComponent::UCombatFXComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UTexture2D> VignetteTex(TEXT("/Game/Effects/Hit/T_HitVignette.T_HitVignette"));
	if (VignetteTex.Succeeded())
	{
		VignetteBrush.SetResourceObject(VignetteTex.Object);
		VignetteBrush.ImageSize = FVector2D(512.f, 256.f);
		VignetteBrush.DrawAs = ESlateBrushDrawType::Image;
	}
}

void UCombatFXComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();

	Trail = NewObject<UMotionTrailComponent>(Owner, TEXT("WeaponTrail"));
	Trail->RegisterComponent();

	Camera = Owner->FindComponentByClass<UCameraComponent>();
	if (Camera)
	{
		CameraBaseRotation = Camera->GetRelativeRotation();
	}

	if (UMeleeHitComponent* Melee = Owner->FindComponentByClass<UMeleeHitComponent>())
	{
		Melee->OnDamageDealt.AddUObject(this, &UCombatFXComponent::OnDamageDealt);
	}
}

void UCombatFXComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HitStopRemaining > 0.f)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		HitStopRemaining = 0.f;
	}
	if (VignetteWidget.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			if (UGameViewportClient* Viewport = World->GetGameViewport())
			{
				Viewport->RemoveViewportWidgetContent(VignetteWidget.ToSharedRef());
			}
		}
		VignetteWidget.Reset();
	}
	Super::EndPlay(EndPlayReason);
}

void UCombatFXComponent::BeginAttack(USceneComponent* Weapon, const FVector& LocalBase, const FVector& LocalTip, bool bMetal, bool bHeavy)
{
	bAttackStick = Weapon != nullptr;
	bAttackMetal = bMetal;
	bAttackHeavy = bHeavy;
	bHitStopThisAttack = false;

	if (Weapon && Trail)
	{
		Trail->Begin(Weapon, NAME_None, FMath::Lerp(LocalBase, LocalTip, TrailStart), LocalTip, bMetal ? IronTrailColor : WoodTrailColor,
			TrailOpacity * (bHeavy ? 1.4f : 1.f), TrailLife);
	}
}

void UCombatFXComponent::EndAttack()
{
	if (Trail)
	{
		Trail->End();
	}
}

void UCombatFXComponent::OnDamageDealt(AActor* Target, float Taken, const FVector& At, const FVector& Dir)
{
	if (!Target)
	{
		return;
	}
	if (Taken > 0.f)
	{
		const EHitFX Type = !bAttackStick ? EHitFX::EnemyHitFist : (bAttackMetal ? EHitFX::EnemyHitIron : EHitFX::EnemyHitWood);
		AHitEffect::Spawn(this, Type, At, Dir, bAttackHeavy ? 1.35f : 1.f, Target);
		if (!bHitStopThisAttack)
		{
			bHitStopThisAttack = true;
			HitStop(bAttackHeavy ? HitStopHeavy : HitStopLight);
		}
		Shake(bAttackHeavy ? 0.9f : 0.4f, 0.18f);
	}
	else if (Target->IsA<AEnemyShield>())
	{
		// blocked by the shield: sparks back at the player
		AHitEffect::Spawn(this, EHitFX::Deflect, At, Dir, 1.f, nullptr);
		Shake(0.5f, 0.15f);
	}
}

void UCombatFXComponent::PlayerHurt(const FVector& At, const FVector& Dir, float Strength)
{
	Strength = FMath::Clamp(Strength, 0.f, 1.f);
	AHitEffect::Spawn(this, EHitFX::PlayerHurt, At, Dir, 0.9f + 0.4f * Strength, GetOwner());
	Shake(0.8f + 1.6f * Strength, 0.25f);
	PulseVignette(0.45f + 0.55f * Strength);
}

void UCombatFXComponent::Guard(EHitFX Type, const FVector& At, const FVector& Dir)
{
	AHitEffect::Spawn(this, Type, At, Dir, 1.f, nullptr);
	switch (Type)
	{
	case EHitFX::PerfectBlock:
		Shake(0.35f, 0.15f);
		HitStop(0.07f);
		break;
	case EHitFX::GuardBreak:
		Shake(1.6f, 0.3f);
		HitStop(0.06f);
		PulseVignette(0.35f);
		break;
	default:
		Shake(0.5f, 0.18f);
		break;
	}
}

void UCombatFXComponent::Shake(float Degrees, float Duration)
{
	Degrees *= ShakeScale;
	if (Degrees <= 0.f || Duration <= 0.f)
	{
		return;
	}
	// keep the stronger of the running and the new shake
	const float Running = ShakeRemaining > 0.f ? ShakeDegrees * FMath::Square(ShakeRemaining / ShakeDuration) : 0.f;
	if (Degrees >= Running)
	{
		ShakeDegrees = Degrees;
		ShakeDuration = Duration;
		ShakeRemaining = Duration;
	}
}

void UCombatFXComponent::ShakeNear(const UObject* WorldContext, const FVector& At, float Degrees, float Radius, float Duration)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(WorldContext, 0);
	UCombatFXComponent* FX = Player ? Player->FindComponentByClass<UCombatFXComponent>() : nullptr;
	if (!FX || Radius <= 0.f)
	{
		return;
	}
	const float Dist = FVector::Dist(Player->GetActorLocation(), At);
	const float K = 1.f - FMath::SmoothStep(Radius * 0.3f, Radius, Dist);
	if (K > 0.01f)
	{
		FX->Shake(Degrees * K, Duration);
	}
}

void UCombatFXComponent::HitStop(float Duration)
{
	if (!bHitStop || Duration <= 0.f)
	{
		return;
	}
	HitStopRemaining = FMath::Max(HitStopRemaining, Duration);
	UGameplayStatics::SetGlobalTimeDilation(this, HitStopDilation);
}

void UCombatFXComponent::PulseVignette(float Strength)
{
	if (!bHurtVignette)
	{
		return;
	}
	VignetteAlpha = FMath::Max(VignetteAlpha, FMath::Clamp(Strength, 0.f, 1.f));

	// created on first use: the pawn is possessed by then
	if (!VignetteWidget.IsValid() && VignetteBrush.GetResourceObject())
	{
		const APawn* Pawn = Cast<APawn>(GetOwner());
		const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
		ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
		if (LocalPlayer && LocalPlayer->ViewportClient)
		{
			TWeakObjectPtr<UCombatFXComponent> Weak(this);
			VignetteWidget = SNew(SImage)
				.Image(&VignetteBrush)
				.Visibility_Lambda([Weak]() { return Weak.IsValid() && Weak->VignetteAlpha > 0.001f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				.ColorAndOpacity_Lambda([Weak]()
				{
					if (!Weak.IsValid())
					{
						return FSlateColor(FLinearColor::Transparent);
					}
					FLinearColor C = Weak->VignetteColor;
					C.A = Weak->VignetteAlpha;
					return FSlateColor(C);
				});
			LocalPlayer->ViewportClient->AddViewportWidgetContent(VignetteWidget.ToSharedRef(), 5);
		}
	}
}

void UCombatFXComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UWorld* World = GetWorld();
	const float RealDelta = World ? World->DeltaRealTimeSeconds : DeltaTime;

	if (HitStopRemaining > 0.f)
	{
		HitStopRemaining -= RealDelta;
		if (HitStopRemaining <= 0.f)
		{
			HitStopRemaining = 0.f;
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}

	if (VignetteAlpha > 0.f)
	{
		VignetteAlpha = FMath::Max(0.f, VignetteAlpha - RealDelta / VignetteFadeTime);
	}

	UpdateShake(RealDelta);
}

void UCombatFXComponent::UpdateShake(float RealDelta)
{
	if (!Camera || ShakeRemaining <= 0.f)
	{
		return;
	}
	ShakeRemaining -= RealDelta;
	ShakeClock += RealDelta;
	if (ShakeRemaining <= 0.f)
	{
		ShakeRemaining = 0.f;
		Camera->SetRelativeRotation(CameraBaseRotation);
		return;
	}
	const float K = ShakeDegrees * FMath::Square(ShakeRemaining / ShakeDuration);
	const float F = 28.f;
	const FRotator Offset(
		K * FMath::PerlinNoise1D(ShakeClock * F),
		K * FMath::PerlinNoise1D(ShakeClock * F + 31.7f),
		0.5f * K * FMath::PerlinNoise1D(ShakeClock * F + 67.3f));
	Camera->SetRelativeRotation(CameraBaseRotation + Offset);
}
