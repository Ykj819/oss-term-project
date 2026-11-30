// Player ambience, see AmbienceComponent.h

#include "AmbienceComponent.h"
#include "BossAudioComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/ReverbEffect.h"

namespace
{
	const FName CaveReverbTag(TEXT("CaveReverb"));
}

UAmbienceComponent::UAmbienceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UAmbienceComponent::BeginPlay()
{
	Super::BeginPlay();

	// both beds loop all the time; only their volumes move
	OutdoorLoop = UCombatAudioSubsystem::SpawnLoop2D(this, ECombatSound::AmbForest, FMath::Max(OutdoorVolume, 0.001f), 3.f);
	CaveLoop = UCombatAudioSubsystem::SpawnLoop2D(this, ECombatSound::AmbCave, 0.001f);

	// stone room: medium-long, fairly dark tail
	CaveReverb = NewObject<UReverbEffect>(this);
	CaveReverb->Density = 1.f;
	CaveReverb->Diffusion = 1.f;
	CaveReverb->Gain = 0.4f;
	CaveReverb->GainHF = 0.6f;
	CaveReverb->DecayTime = CaveReverbDecay;
	CaveReverb->DecayHFRatio = 0.6f;
	CaveReverb->ReflectionsGain = 0.4f;
	CaveReverb->ReflectionsDelay = 0.02f;
	CaveReverb->LateGain = 1.2f;
	CaveReverb->LateDelay = 0.03f;
}

void UAmbienceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetReverb(false);
	for (UAudioComponent* Loop : { OutdoorLoop.Get(), CaveLoop.Get() })
	{
		if (Loop)
		{
			Loop->Stop();
		}
	}
	OutdoorLoop = nullptr;
	CaveLoop = nullptr;
	Super::EndPlay(EndPlayReason);
}

bool UAmbienceComponent::IsCaveHit(const FHitResult& Hit) const
{
	const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Hit.GetComponent());
	const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
	if (!Asset)
	{
		return false;
	}
	const FString Name = Asset->GetName();
	for (const FString& Key : CaveMeshKeywords)
	{
		if (Name.Contains(Key))
		{
			return true;
		}
	}
	return false;
}

bool UAmbienceComponent::CheckInCave() const
{
	const AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AmbienceCave), true, Owner);
	const FVector Head = Owner->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	FHitResult Hit;

	// a tunnel ceiling overhead
	if (World->LineTraceSingleByChannel(Hit, Head, Head + FVector(0.f, 0.f, 1500.f), ECC_Visibility, Params) && IsCaveHit(Hit))
	{
		return true;
	}
	// a shaft (open at the top): walls of it on most sides
	int32 Walls = 0;
	for (int32 i = 0; i < 6; ++i)
	{
		const FVector Dir = FRotator(0.f, i * 60.f, 0.f).Vector();
		if (World->LineTraceSingleByChannel(Hit, Head, Head + Dir * 700.f, ECC_Visibility, Params) && IsCaveHit(Hit))
		{
			++Walls;
		}
	}
	return Walls >= 4;
}

void UAmbienceComponent::SetReverb(bool bOn)
{
	if (bOn == bReverbActive)
	{
		return;
	}
	bReverbActive = bOn;
	if (bOn && CaveReverb && CaveReverbVolume > 0.f)
	{
		UGameplayStatics::ActivateReverbEffect(this, CaveReverb, CaveReverbTag, 10.f, CaveReverbVolume, CrossfadeTime);
	}
	else
	{
		UGameplayStatics::DeactivateReverbEffect(this, CaveReverbTag);
	}
}

void UAmbienceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextCheckTime)
	{
		NextCheckTime = Now + 0.25f;
		bInCave = CheckInCave();
		SetReverb(bInCave);
	}

	const float Rate = 1.f / FMath::Max(CrossfadeTime, 0.1f);
	CaveAlpha = FMath::FInterpConstantTo(CaveAlpha, bInCave ? 1.f : 0.f, DeltaTime, Rate);
	FightAlpha = FMath::FInterpConstantTo(FightAlpha, UBossAudioComponent::IsAnyFightActive() ? 1.f : 0.f, DeltaTime, 0.5f);
	const float Duck = FMath::Lerp(1.f, BossFightDuck, FightAlpha);

	// equal-power crossfade; a tiny floor keeps the components alive (volume 0 can stop / virtualize them)
	const float Out = OutdoorVolume * FMath::Cos(CaveAlpha * HALF_PI) * Duck;
	const float In = CaveVolume * FMath::Sin(CaveAlpha * HALF_PI) * Duck;
	if (OutdoorLoop)
	{
		OutdoorLoop->SetVolumeMultiplier(FMath::Max(Out, 0.001f));
	}
	if (CaveLoop)
	{
		CaveLoop->SetVolumeMultiplier(FMath::Max(In, 0.001f));
	}
}
