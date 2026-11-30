// Boss fight audio shared by all bosses: music (fades in when the fight starts, out when it ends or the player dies),
// voice (roar / growl on engage and phase 2), distance-based footsteps, victory sting, one looping ambience (storm).
// Attack impacts go through the boss's UMeleeHitComponent SwingSound (set per action in its ScheduleHitWindow).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatAudio.h"
#include "BossAudioComponent.generated.h"

class UAudioComponent;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class UBossAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UBossAudioComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Fight begins: music in, voice */
	void StartFight();

	/** Fight over: music out; bVictory = the boss died -> victory sting */
	void EndFight(bool bVictory);

	/** Some boss fight is running (the outdoor ambience ducks under the boss music) */
	static bool IsAnyFightActive() { return ActiveFights > 0; }

	/** Roar / growl (phase 2, the tree's roar) */
	void PlayVoice(float VolumeScale = 1.f);

	/** One looping ambience (e.g. the leaf storm); Volume <= 0 stops it */
	void SetLoop(ECombatSound Sound, float Volume);

	/** Music: placeholder loop by default; pick another ECombatSound (import a track as /Game/Audio/Combat/<Name>/SFX_<Name>_01) */
	UPROPERTY(EditAnywhere, Category="Boss Audio")
	ECombatSound Music = ECombatSound::BossMusic;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (ClampMin = 0))
	float MusicVolume = 0.55f;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (ClampMin = 0))
	float MusicFadeIn = 2.f;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (ClampMin = 0))
	float MusicFadeOut = 3.f;

	UPROPERTY(EditAnywhere, Category="Boss Audio")
	ECombatSound Voice = ECombatSound::None;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (ClampMin = 0))
	float VoiceVolume = 1.4f;

	UPROPERTY(EditAnywhere, Category="Boss Audio")
	float VoicePitch = 1.f;

	/** Played every StepDistance cm walked on the ground (None = no footsteps) */
	UPROPERTY(EditAnywhere, Category="Boss Audio")
	ECombatSound StepSound = ECombatSound::None;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (Units = "cm", ClampMin = 10))
	float StepDistance = 250.f;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (ClampMin = 0))
	float StepVolume = 1.f;

	UPROPERTY(EditAnywhere, Category="Boss Audio")
	float StepPitch = 1.f;

	UPROPERTY(EditAnywhere, Category="Boss Audio", meta = (ClampMin = 0))
	float VictoryVolume = 1.f;

private:

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComp;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopComp;

	ECombatSound LoopSound = ECombatSound::None;
	bool bFighting = false;
	static int32 ActiveFights;
	float StepAccum = 0.f;

	void StopMusic();
	bool IsPlayerDead() const;
};
