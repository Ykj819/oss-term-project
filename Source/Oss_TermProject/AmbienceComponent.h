// Player ambience: an outdoor bed (wind, leaves, birds) that crossfades to a cave bed (dark air, water drips) while the
// player is inside a StoneTunnel / StoneShaft mesh, plus a cave reverb on everything with a reverb send (3D combat
// sounds, footsteps). Ducks under boss music. Detection = traces from the player's head (no volumes to place).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatAudio.h"
#include "AmbienceComponent.generated.h"

class UAudioComponent;
class UReverbEffect;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class UAmbienceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAmbienceComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, Category="Ambience", meta = (ClampMin = 0))
	float OutdoorVolume = 0.7f;

	UPROPERTY(EditAnywhere, Category="Ambience", meta = (ClampMin = 0))
	float CaveVolume = 0.8f;

	/** Ambience level during a boss fight (multiplier) */
	UPROPERTY(EditAnywhere, Category="Ambience", meta = (ClampMin = 0, ClampMax = 1))
	float BossFightDuck = 0.3f;

	/** Seconds to crossfade outdoor <-> cave */
	UPROPERTY(EditAnywhere, Category="Ambience", meta = (ClampMin = 0.1))
	float CrossfadeTime = 1.5f;

	/** Static meshes whose name contains one of these count as "inside a cave" */
	UPROPERTY(EditAnywhere, Category="Ambience")
	TArray<FString> CaveMeshKeywords = { TEXT("StoneTunnel"), TEXT("StoneShaft") };

	/** Cave reverb strength (0 = no reverb) */
	UPROPERTY(EditAnywhere, Category="Ambience", meta = (ClampMin = 0, ClampMax = 1))
	float CaveReverbVolume = 0.8f;

	UPROPERTY(EditAnywhere, Category="Ambience", meta = (ClampMin = 0.1, Units = "s"))
	float CaveReverbDecay = 2.4f;

	UFUNCTION(BlueprintPure, Category="Ambience")
	bool IsInCave() const { return bInCave; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> OutdoorLoop;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> CaveLoop;

	UPROPERTY(Transient)
	TObjectPtr<UReverbEffect> CaveReverb;

	bool bInCave = false;
	bool bReverbActive = false;
	float CaveAlpha = 0.f;
	float FightAlpha = 0.f;
	float NextCheckTime = 0.f;

	bool CheckInCave() const;
	bool IsCaveHit(const FHitResult& Hit) const;
	void SetReverb(bool bOn);
};
