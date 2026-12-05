// Last boss (2026-11-29, temporary weapon set): the painter woman (SKM_LastBoss on the mannequin skeleton). She never
// fights in melee: every attack is the same summon gesture (MM_LastBoss_Summon, right hand thrown forward with the fingers
// spread) and at the moment the hand opens a giant weapon appears (ASummonedWeapon):
//   SwordSweep - a sword sweeps a wide fan in front of her (close range)
//   SwordRain  - 5 (phase 2: 7) swords drop from the sky around the player, one after another
//   Spear      - a spear beside her thrusts in a straight line at the player (phase 2: one from each side)
//   Axe        - an axe above the player follows them, then chops down
//   Arrows     - 3 arrows fly out up / left / right, turn and dash at the player (phase 2: 5)
// Walks with ABP_Unarmed between casts when the player is far. Separate from the three fence bosses: its defeat is saved
// ("LastBoss") but does not count toward the DisableFence.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LastBoss.generated.h"

class UStatsComponent;
class UAnimSequenceBase;
class ASummonedWeapon;
class SWidget;

UENUM(BlueprintType)
enum class ELastBossAttack : uint8
{
	None,
	SwordSweep,
	SwordRain,
	Spear,
	Axe,
	Arrows
};

UENUM(BlueprintType)
enum class ELastBossState : uint8
{
	Dormant,	// waiting for the player
	Recover,	// pause between casts, turns toward the player
	Approach,	// walking at the player (too far to cast)
	Cast,		// summon gesture
	Leap,		// jumping far back in an arc, away from a player who got too close
	Dead
};

UCLASS()
class ALastBoss : public ACharacter
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStatsComponent* Stats;

	/** Music, victory (BossAudioComponent.h) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class UBossAudioComponent* BossAudio;

public:

	ALastBoss();

	virtual void Tick(float DeltaSeconds) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	/** Back home, full health, waiting again (player died / rested). Does nothing once defeated */
	void ResetBoss();

	UFUNCTION(BlueprintPure, Category="Boss")
	bool IsDefeated() const { return State == ELastBossState::Dead; }

	/** Id in the save game / UBossProgressSubsystem */
	static const FName BossId;

protected:

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- Setup ----

	/** Body size relative to the player */
	UPROPERTY(EditDefaultsOnly, Category="Boss|Setup", meta = (ClampMin = 0.5))
	float BossScale = 1.2f;

	UPROPERTY(EditAnywhere, Category="Boss|Setup")
	FName SlotName = TEXT("DefaultSlot");

	UPROPERTY(EditAnywhere, Category="Boss")
	FText BossName = NSLOCTEXT("LastBoss", "Name", "The Painter");

	UPROPERTY(EditAnywhere, Category="Boss", meta = (ClampMin = 1))
	float BossHealth = 1000.f;

	UPROPERTY(EditAnywhere, Category="Boss", meta = (ClampMin = 0))
	int32 SoulReward = 500;

	/** Seconds after her death until the "BACK TO REAL WORLD" ending portal appears where she fell */
	UPROPERTY(EditAnywhere, Category="Boss", meta = (ClampMin = 0))
	float PortalDelay = 5.f;

	UPROPERTY(EditAnywhere, Category="Boss|Animations")
	TSoftObjectPtr<UAnimSequenceBase> SummonAnim;

	/** Fraction of SummonAnim where the hand is fully forward and open (frame 50 of 112) -> the weapons appear */
	UPROPERTY(EditAnywhere, Category="Boss|Animations", meta = (ClampMin = 0, ClampMax = 1))
	float SummonFraction = 0.44f;

	// ---- AI ----

	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm")) float AggroRange = 2200.f;

	/** Detection ignores a player more than this far above / below her (capsule centres), however close in 2D */
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm", ClampMin = 0)) float AggroHeight = 300.f;

	/** Farther than this: walks closer before casting */
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm")) float CastRange = 2000.f;

	/** Closer than this: the sword sweep is preferred */
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm")) float CloseRange = 500.f;

	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm/s")) float WalkSpeed = 220.f;

	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "Degrees")) float TurnRate = 140.f;

	/** Pause after a cast (min, max); phase 2 uses PhaseTwoRecoverScale of it */
	UPROPERTY(EditAnywhere, Category="Boss|AI") FVector2D RecoverTime = FVector2D(1.0f, 1.8f);

	/** Back leap: when the player is within LeapTriggerRange, each decision leaps away with LeapChance (cooldown LeapCooldown),
	 *  LeapDistance far over LeapTime seconds (an arc under gravity; a direction with ground and no wall is searched) */
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm")) float LeapTriggerRange = 500.f;
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (ClampMin = 0, ClampMax = 1)) float LeapChance = 0.35f;
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "s")) float LeapCooldown = 6.f;
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "cm")) float LeapDistance = 1100.f;
	UPROPERTY(EditAnywhere, Category="Boss|AI", meta = (Units = "s", ClampMin = 0.3)) float LeapTime = 1.2f;

	// ---- Phase 2 ----

	UPROPERTY(EditAnywhere, Category="Boss|Phase 2", meta = (ClampMin = 0, ClampMax = 1)) float PhaseTwoHealth = 0.5f;
	UPROPERTY(EditAnywhere, Category="Boss|Phase 2", meta = (ClampMin = 0.5)) float PhaseTwoPlayRate = 1.15f;
	UPROPERTY(EditAnywhere, Category="Boss|Phase 2", meta = (ClampMin = 0.1)) float PhaseTwoRecoverScale = 0.65f;

	// ---- Weapons ----

	UPROPERTY(EditAnywhere, Category="Boss|Weapons") float SweepDamage = 35.f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") float RainDamage = 25.f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") float SpearDamage = 35.f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") float AxeDamage = 45.f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") float ArrowDamage = 18.f;

	UPROPERTY(EditAnywhere, Category="Boss|Weapons", meta = (ClampMin = 0.2)) float SwordScale = 1.f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons", meta = (ClampMin = 0.2)) float SpearScale = 1.f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons", meta = (ClampMin = 0.2)) float AxeScale = 1.2f;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons", meta = (ClampMin = 0.2)) float ArrowScale = 1.f;

	/** Sword rain: swords in phase 1 / phase 2, spread radius around the player */
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") int32 RainCount = 5;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") int32 RainCountPhaseTwo = 7;
	UPROPERTY(EditAnywhere, Category="Boss|Weapons", meta = (Units = "cm")) float RainSpread = 380.f;

	/** Height of the swept sword above the ground (the player must roll through it) */
	UPROPERTY(EditAnywhere, Category="Boss|Weapons", meta = (Units = "cm")) float SweepHeight = 105.f;

	/** Draw the weapons' hit shapes */
	UPROPERTY(EditAnywhere, Category="Boss|Weapons") bool bDebugHits = false;

	// ---- Runtime ----

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss")
	ELastBossState State = ELastBossState::Dormant;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss")
	ELastBossAttack CurrentAttack = ELastBossAttack::None;

	bool bPhaseTwo = false;
	float StateEndTime = 0.f;
	float CastStartTime = 0.f;
	float CastSummonTime = 0.f;
	ELastBossAttack LastAttack = ELastBossAttack::None;
	int32 SameAttackCount = 0;

	FTransform HomeTransform;

	FTimerHandle SummonTimer;
	FTimerHandle CastEndTimer;

	TArray<TWeakObjectPtr<ASummonedWeapon>> Weapons;

	/** paint gathering in the hand during a cast */
	TWeakObjectPtr<class AHitEffect> GatherFX;
	/** phase 2: next puff of floating paint motes */
	float NextAuraTime = 0.f;
	float NextLeapTime = 0.f;
	float LeapStartTime = 0.f;
	void StopGather();

	TSharedPtr<SWidget> HealthBar;

	// ---- Helpers ----

	APawn* GetPlayer() const;
	void GetPlayerOffset(const APawn* Player, float& OutDistance, float& OutYaw) const;
	float PlayRate() const { return bPhaseTwo ? PhaseTwoPlayRate : 1.f; }
	void SetLocomotionRate(bool bLocomotion);
	void FaceTowards(const FVector& Location, float DeltaSeconds, float DegreesPerSecond);

	void Engage();
	void Decide();
	ELastBossAttack PickAttack(float Distance) const;
	void StartCast(ELastBossAttack Attack);
	void SummonWeapons();
	void EndCast();
	void EnterRecover(float Extra = 0.f);
	/** Leaps away from Player if a landing spot is found; false = nothing done */
	bool TryLeap(const APawn* Player);

	ASummonedWeapon* SpawnWeapon(APawn* Player, const struct FSummonSpec& Spec);
	void ClearWeapons();

	UFUNCTION()
	void HandleDeath(AActor* DamageCauser);

	void ShowHealthBar(bool bShow);
};
