// Combat sound effects, see CombatAudio.h

#include "CombatAudio.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Oss_TermProject.h"

static UCombatAudioSubsystem* GetCombatAudio(const UObject* WorldContext);

void UCombatAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UEnum* Enum = StaticEnum<ECombatSound>();
	const int32 Num = int32(ECombatSound::Count);
	Sets.SetNum(Num);
	LastIndex.Init(-1, Num);

	int32 Loaded = 0;
	for (int32 i = 1; i < Num; ++i)
	{
		const FString Name = Enum->GetNameStringByValue(i);
		// variants _01, _02, ... until one is missing
		for (int32 v = 1; v <= 16; ++v)
		{
			const FString Path = FString::Printf(TEXT("/Game/Audio/Combat/%s/SFX_%s_%02d.SFX_%s_%02d"), *Name, *Name, v, *Name, v);
			USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Sound)
			{
				break;
			}
			Sets[i].Add(Sound);
			AllSounds.Add(Sound);
			++Loaded;
		}
		if (Sets[i].Num() == 0)
		{
			UE_LOG(LogOss_TermProject, Warning, TEXT("Combat audio: no sounds in /Game/Audio/Combat/%s (run Tools/import_combat_sounds.py)"), *Name);
		}
	}
	UE_LOG(LogOss_TermProject, Log, TEXT("Combat audio: %d sounds loaded"), Loaded);

	Attenuation = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& A = Attenuation->Attenuation;
	A.bAttenuate = true;
	A.bSpatialize = true;
	A.AttenuationShape = EAttenuationShape::Sphere;
	A.AttenuationShapeExtents = FVector(400.f, 0.f, 0.f);	// inner radius: full volume
	A.FalloffDistance = 3600.f;
	A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	A.NonSpatializedRadiusStart = 300.f;					// close to the listener: blends to plain stereo (no hard panning)
	A.NonSpatializedRadiusEnd = 100.f;
	A.NonSpatializedRadiusMode = ENonSpatializedRadiusSpeakerMapMode::OmniDirectional;

	AmbientAttenuation = NewObject<USoundAttenuation>(this);
	AmbientAttenuation->Attenuation = A;
	AmbientAttenuation->Attenuation.AttenuationShapeExtents = FVector(150.f, 0.f, 0.f);
	AmbientAttenuation->Attenuation.FalloffDistance = 1800.f;
}

UAudioComponent* UCombatAudioSubsystem::SpawnLoopAttached(USceneComponent* Component, ECombatSound Sound, float Volume)
{
	if (Sound == ECombatSound::None || !Component)
	{
		return nullptr;
	}
	UCombatAudioSubsystem* Self = GetCombatAudio(Component);
	USoundBase* Asset = Self ? Self->Pick(Sound) : nullptr;
	if (!Asset)
	{
		return nullptr;
	}
	// random start so neighbouring loops don't play in sync
	const float Start = FMath::FRandRange(0.f, FMath::Max(Asset->GetDuration() - 0.5f, 0.f));
	return UGameplayStatics::SpawnSoundAttached(Asset, Component, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
		true, Volume, 1.f, Start, Self->AmbientAttenuation, nullptr, false);
}

USoundBase* UCombatAudioSubsystem::Pick(ECombatSound Sound)
{
	const int32 i = int32(Sound);
	if (!Sets.IsValidIndex(i) || Sets[i].Num() == 0)
	{
		return nullptr;
	}
	const TArray<USoundBase*>& Set = Sets[i];
	int32 Index = FMath::RandRange(0, Set.Num() - 1);
	if (Set.Num() > 1 && Index == LastIndex[i])
	{
		Index = (Index + 1 + FMath::RandRange(0, Set.Num() - 2)) % Set.Num();
	}
	LastIndex[i] = Index;
	return Set[Index];
}

static UCombatAudioSubsystem* GetCombatAudio(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UCombatAudioSubsystem>() : nullptr;
}

void UCombatAudioSubsystem::Play(const UObject* WorldContext, ECombatSound Sound, const FVector& Location, float Volume, float Pitch)
{
	if (Sound == ECombatSound::None)
	{
		return;
	}
	UCombatAudioSubsystem* Self = GetCombatAudio(WorldContext);
	USoundBase* Asset = Self ? Self->Pick(Sound) : nullptr;
	if (Asset)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Asset, Location, Volume, Pitch * FMath::FRandRange(0.96f, 1.04f),
			0.f, Self->Attenuation);
	}
}

void UCombatAudioSubsystem::Play2D(const UObject* WorldContext, ECombatSound Sound, float Volume, float Pitch)
{
	if (Sound == ECombatSound::None)
	{
		return;
	}
	UCombatAudioSubsystem* Self = GetCombatAudio(WorldContext);
	if (USoundBase* Asset = Self ? Self->Pick(Sound) : nullptr)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Asset, Volume, Pitch);
	}
}

USoundAttenuation* UCombatAudioSubsystem::GetAttenuation(const UObject* WorldContext)
{
	UCombatAudioSubsystem* Self = GetCombatAudio(WorldContext);
	return Self ? Self->Attenuation.Get() : nullptr;
}

UAudioComponent* UCombatAudioSubsystem::SpawnLoop2D(const UObject* WorldContext, ECombatSound Sound, float Volume, float FadeIn, bool bUISound)
{
	if (Sound == ECombatSound::None)
	{
		return nullptr;
	}
	UCombatAudioSubsystem* Self = GetCombatAudio(WorldContext);
	USoundBase* Asset = Self ? Self->Pick(Sound) : nullptr;
	if (!Asset)
	{
		return nullptr;
	}
	// not auto-destroyed: the owner fades / stops it
	UAudioComponent* Comp = UGameplayStatics::CreateSound2D(WorldContext, Asset, Volume, 1.f, 0.f, nullptr, false, false);
	if (Comp)
	{
		Comp->bIsUISound = bUISound;		// UI sounds keep playing while the game is paused (title screen)
		if (FadeIn > 0.f)
		{
			Comp->FadeIn(FadeIn, Volume);
		}
		else
		{
			Comp->Play();
		}
	}
	return Comp;
}

void UCombatAudioSubsystem::PlayAttached(USceneComponent* Component, ECombatSound Sound, float Volume, float Pitch)
{
	if (Sound == ECombatSound::None || !Component)
	{
		return;
	}
	UCombatAudioSubsystem* Self = GetCombatAudio(Component);
	USoundBase* Asset = Self ? Self->Pick(Sound) : nullptr;
	if (Asset)
	{
		UGameplayStatics::SpawnSoundAttached(Asset, Component, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
			true, Volume, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.f, Self->Attenuation);
	}
}
