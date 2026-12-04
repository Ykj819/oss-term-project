// Player combat feedback (on AOss_TermProjectCharacter):
//  - weapon trail (UMotionTrailComponent) while a weapon hit window is open: wood = warm white, iron = cold white
//  - hits the player lands (UMeleeHitComponent::OnDamageDealt): AHitEffect at the impact + target flash, hit stop
//    (global time dilation for a few hundredths of a second), small camera shake; hits on a raised shield spark
//  - hits the player takes / guards: AHitEffect, camera shake, red screen-edge vignette (Slate, T_HitVignette)
//  - ShakeNear(): camera shake from world events (boss slams, phase changes), fading with the distance to the player
// Camera shake = small rotation offsets on the owner's camera component (its relative rotation is restored after).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Styling/SlateBrush.h"
#include "HitEffect.h"
#include "CombatFXComponent.generated.h"

class UMotionTrailComponent;
class UCameraComponent;
class SWidget;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class UCombatFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCombatFXComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** A hit window opened. Weapon = component whose local Z runs along the blade (null = fists: no trail) */
	void BeginAttack(USceneComponent* Weapon, const FVector& LocalBase, const FVector& LocalTip, bool bMetal, bool bHeavy);

	/** The hit window closed (the trail fades out by itself) */
	void EndAttack();

	/** The player was damaged. Strength 0..1 (share of max health) */
	void PlayerHurt(const FVector& At, const FVector& Dir, float Strength);

	/** The player's guard took a hit: BlockWood / BlockIron / PerfectBlock / GuardBreak */
	void Guard(EHitFX Type, const FVector& At, const FVector& Dir);

	/** Rotation shake of the camera, in degrees */
	void Shake(float Degrees, float Duration);

	/** Shakes player 0's camera: full Degrees within Radius * 0.3 of At, nothing beyond Radius */
	static void ShakeNear(const UObject* WorldContext, const FVector& At, float Degrees, float Radius, float Duration = 0.35f);

	/** Freezes the world for Duration real seconds (global time dilation) */
	void HitStop(float Duration);

	/** Flashes the red screen edges, 0..1 */
	void PulseVignette(float Strength);

protected:

	/** Short world freeze when a hit lands */
	UPROPERTY(EditAnywhere, Category="Combat FX|Hit Stop")
	bool bHitStop = true;

	UPROPERTY(EditAnywhere, Category="Combat FX|Hit Stop", meta = (ClampMin = 0, Units = "s"))
	float HitStopLight = 0.06f;

	UPROPERTY(EditAnywhere, Category="Combat FX|Hit Stop", meta = (ClampMin = 0, Units = "s"))
	float HitStopHeavy = 0.1f;

	/** World speed during the hit stop */
	UPROPERTY(EditAnywhere, Category="Combat FX|Hit Stop", meta = (ClampMin = 0.001, ClampMax = 1))
	float HitStopDilation = 0.03f;

	/** Seconds a trail point stays visible */
	UPROPERTY(EditAnywhere, Category="Combat FX|Trail", meta = (ClampMin = 0.02, Units = "s"))
	float TrailLife = 0.14f;

	/** Trail opacity at the tip (heavy attacks x1.4) */
	UPROPERTY(EditAnywhere, Category="Combat FX|Trail", meta = (ClampMin = 0))
	float TrailOpacity = 0.45f;

	/** Share of the weapon length (from the base end) the trail leaves out: the handle */
	UPROPERTY(EditAnywhere, Category="Combat FX|Trail", meta = (ClampMin = 0, ClampMax = 0.9))
	float TrailStart = 0.42f;

	UPROPERTY(EditAnywhere, Category="Combat FX|Trail")
	FLinearColor WoodTrailColor = FLinearColor(1.f, 0.93f, 0.8f);

	UPROPERTY(EditAnywhere, Category="Combat FX|Trail")
	FLinearColor IronTrailColor = FLinearColor(0.75f, 0.88f, 1.f);

	/** Red screen edges when hurt */
	UPROPERTY(EditAnywhere, Category="Combat FX|Screen")
	bool bHurtVignette = true;

	UPROPERTY(EditAnywhere, Category="Combat FX|Screen")
	FLinearColor VignetteColor = FLinearColor(0.75f, 0.02f, 0.f);

	UPROPERTY(EditAnywhere, Category="Combat FX|Screen", meta = (ClampMin = 0.05, Units = "s"))
	float VignetteFadeTime = 0.5f;

	/** Multiplies every camera shake (0 = none) */
	UPROPERTY(EditAnywhere, Category="Combat FX|Screen", meta = (ClampMin = 0))
	float ShakeScale = 1.f;

private:

	void OnDamageDealt(AActor* Target, float Taken, const FVector& At, const FVector& Dir);
	void UpdateShake(float RealDelta);

	UPROPERTY(Transient)
	TObjectPtr<UMotionTrailComponent> Trail;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	FSlateBrush VignetteBrush;

	TSharedPtr<SWidget> VignetteWidget;
	float VignetteAlpha = 0.f;

	// current attack
	bool bAttackMetal = false;
	bool bAttackHeavy = false;
	bool bAttackStick = false;
	bool bHitStopThisAttack = false;

	// hit stop / shake (real time)
	float HitStopRemaining = 0.f;
	float ShakeRemaining = 0.f;
	float ShakeDuration = 0.f;
	float ShakeDegrees = 0.f;
	float ShakeClock = 0.f;
	FRotator CameraBaseRotation = FRotator::ZeroRotator;
};
