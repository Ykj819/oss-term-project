// Boss fight audio, see BossAudioComponent.h

#include "BossAudioComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "StatsComponent.h"

int32 UBossAudioComponent::ActiveFights = 0;

UBossAudioComponent::UBossAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = 0.f;
}

void UBossAudioComponent::StartFight()
{
	if (bFighting)
	{
		return;
	}
	bFighting = true;
	++ActiveFights;
	PlayVoice();
	StopMusic();
	MusicComp = UCombatAudioSubsystem::SpawnLoop2D(this, Music, MusicVolume, MusicFadeIn);
}

void UBossAudioComponent::EndFight(bool bVictory)
{
	const bool bWasFighting = bFighting;
	bFighting = false;
	if (bWasFighting)
	{
		ActiveFights = FMath::Max(ActiveFights - 1, 0);
	}
	StopMusic();
	SetLoop(LoopSound, 0.f);
	if (bVictory && bWasFighting)
	{
		UCombatAudioSubsystem::Play2D(this, ECombatSound::BossVictory, VictoryVolume);
	}
}

void UBossAudioComponent::PlayVoice(float VolumeScale)
{
	if (const AActor* Owner = GetOwner())
	{
		UCombatAudioSubsystem::PlayAttached(Owner->GetRootComponent(), Voice, VoiceVolume * VolumeScale, VoicePitch);
	}
}

void UBossAudioComponent::SetLoop(ECombatSound Sound, float Volume)
{
	if (Volume <= 0.001f || Sound == ECombatSound::None)
	{
		if (LoopComp)
		{
			LoopComp->FadeOut(0.5f, 0.f);
			LoopComp = nullptr;
		}
		return;
	}
	if (LoopComp && LoopSound != Sound)
	{
		LoopComp->Stop();
		LoopComp = nullptr;
	}
	LoopSound = Sound;
	if (!LoopComp)
	{
		LoopComp = UCombatAudioSubsystem::SpawnLoop2D(this, Sound, Volume);
	}
	else
	{
		LoopComp->SetVolumeMultiplier(Volume);
	}
}

void UBossAudioComponent::StopMusic()
{
	if (MusicComp)
	{
		MusicComp->FadeOut(MusicFadeOut, 0.f);
		MusicComp = nullptr;
	}
}

bool UBossAudioComponent::IsPlayerDead() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UStatsComponent* Stats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	return Stats && Stats->IsDead();
}

void UBossAudioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bFighting)
	{
		bFighting = false;
		ActiveFights = FMath::Max(ActiveFights - 1, 0);
	}
	if (MusicComp)
	{
		MusicComp->Stop();
		MusicComp = nullptr;
	}
	if (LoopComp)
	{
		LoopComp->Stop();
		LoopComp = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UBossAudioComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// the player died: the music fades right away (the boss resets later, at the respawn)
	if (bFighting && IsPlayerDead())
	{
		EndFight(false);
	}

	// footsteps from the distance walked
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (StepSound == ECombatSound::None || !Character || Character->IsHidden())
	{
		return;
	}
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const float Speed = Character->GetVelocity().Size2D();
	if (!Movement || !Movement->IsMovingOnGround() || Speed < 30.f)
	{
		StepAccum = FMath::Min(StepAccum, StepDistance * 0.5f);	// first step soon after starting to move
		return;
	}
	StepAccum += Speed * DeltaTime;
	if (StepAccum >= StepDistance)
	{
		StepAccum -= StepDistance;
		const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
		// running is a little louder
		const float Volume = StepVolume * FMath::GetMappedRangeValueClamped(FVector2D(100.f, 900.f), FVector2D(0.8f, 1.2f), Speed);
		UCombatAudioSubsystem::Play(this, StepSound, Character->GetActorLocation() - FVector(0.f, 0.f, HalfHeight), Volume, StepPitch);
	}
}
