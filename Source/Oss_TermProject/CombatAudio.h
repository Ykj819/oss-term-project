// Combat sound effects: one place that loads /Game/Audio/Combat/<Name>/SFX_<Name>_0N (from
// Export/Sounds/gen_combat_sounds.py + Tools/import_combat_sounds.py) and plays a random variant in 3D.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CombatAudio.generated.h"

class USoundBase;
class USoundAttenuation;

/** Folder / asset name = enum name (keep in sync with SOUNDS in gen_combat_sounds.py) */
UENUM(BlueprintType)
enum class ECombatSound : uint8
{
	None,
	SwingLight,
	SwingHeavy,
	SwingFist,
	HitWood,
	HitIron,
	HitFist,
	BlockWood,
	BlockIron,
	PerfectBlock,
	GuardBreak,
	PlayerHurt,
	ShieldBlock,
	RockImpact,
	DeathPoof,
	// bosses (Export/Sounds/gen_boss_sounds.py)
	BossSlam,
	BossSlamBig,
	BossStomp,
	HeavyStep,
	FishRoar,
	PawStep,
	WolfBite,
	WolfClaw,
	WolfCharge,
	WolfGrowl,
	BranchSwing,
	TreeGroan,
	RootRumble,
	RootBurst,
	StormWind,		// loop
	SummonCast,
	WeaponAppear,
	BladeSweep,
	SwordWhistle,
	BladeImpact,
	SpearThrust,
	AxeChop,
	ArrowWhiz,
	ArrowImpact,
	FogPass,
	BossVictory,
	BossMusic,		// loop
	RainLoop,		// loop: Fishman phase-2 rain (BossWeatherComponent)
	// world / systems (Export/Sounds/gen_world_sounds.py)
	BonfireLoop,	// loop, 3D on every bonfire
	BonfireRest,
	PotionSlosh,
	PotionDrink,
	SoulGain,
	SoulRetrieve,
	LevelUp,
	MenuOpen,
	MenuClose,
	MenuConfirm,
	YouDied,
	FenceFall,
	TravelWhoosh,
	// ambience / music loops (Export/Sounds/gen_ambience_sounds.py)
	AmbForest,		// loop: outdoor bed (UAmbienceComponent)
	AmbCave,		// loop: inside StoneTunnel / StoneShaft
	SnowWind,		// loop: Wolf phase-2 blizzard (BossWeatherComponent)
	TitleMusic,		// loop: title screen (user's "Start theme", Export/Sounds/Music)
	EnemyStep,		// soft plush footstep of every enemy (no grit / rattle)
	LastBossMusic,	// loop: last boss fight (user's "Danza de las", Export/Sounds/Music)
	Count UMETA(Hidden)
};

UCLASS()
class UCombatAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Plays a random variant (never the same one twice in a row) at Location, with a little pitch jitter */
	static void Play(const UObject* WorldContext, ECombatSound Sound, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);

	/** Same, but follows Component (for sounds on a moving character) */
	static void PlayAttached(USceneComponent* Component, ECombatSound Sound, float Volume = 1.f, float Pitch = 1.f);

	/** Non-spatial (UI-like: victory sting) */
	static void Play2D(const UObject* WorldContext, ECombatSound Sound, float Volume = 1.f, float Pitch = 1.f);

	/** Kept-alive component for a looping sound (asset imported with looping on): 2D, faded in over FadeIn seconds.
	 *  The caller owns it (Stop / FadeOut + forget) */
	static class UAudioComponent* SpawnLoop2D(const UObject* WorldContext, ECombatSound Sound, float Volume = 1.f, float FadeIn = 0.f, bool bUISound = false);

	/** The shared 3D falloff (also gives the sound a reverb send, so cave reverb reaches it) */
	static USoundAttenuation* GetAttenuation(const UObject* WorldContext);

	/** Looping 3D ambience on Component (destroyed with its actor), short range: full volume within ~1.5 m, gone at ~20 m */
	static class UAudioComponent* SpawnLoopAttached(USceneComponent* Component, ECombatSound Sound, float Volume = 1.f);

private:

	USoundBase* Pick(ECombatSound Sound);

	/** keeps every loaded sound alive (Sets holds raw pointers into it) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> AllSounds;

	/** 3D falloff shared by all combat sounds: full volume within ~4 m, silent at ~40 m */
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	/** short-range falloff for ambience loops (bonfires) */
	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> AmbientAttenuation;

	TArray<TArray<USoundBase*>> Sets;
	TArray<int32> LastIndex;
};
