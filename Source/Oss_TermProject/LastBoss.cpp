// Last boss: summons giant weapons with one gesture, see LastBoss.h

#include "LastBoss.h"
#include "KeepLoaded.h"
#include "SummonedWeapon.h"
#include "HitEffect.h"
#include "BossAudioComponent.h"
#include "StatsComponent.h"
#include "BossHealthBar.h"
#include "BossProgressSubsystem.h"
#include "Oss_TermProjectCharacter.h"
#include "Oss_TermProject.h"
#include "HUDBanner.h"
#include "RealWorldPortal.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

const FName ALastBoss::BossId(TEXT("LastBoss"));

namespace
{
	constexpr float BaseCapsuleRadius = 42.f;
	constexpr float BaseCapsuleHalfHeight = 96.f;
	constexpr float FallbackCastLength = 1.85f;		// MM_LastBoss_Summon length, used if the anim is missing
}

ALastBoss::ALastBoss()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(BaseCapsuleRadius * BossScale, BaseCapsuleHalfHeight * BossScale);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BossMesh(TEXT("/Game/Characters/LastBoss/SKM_LastBoss.SKM_LastBoss"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannyMesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (BossMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(BossMesh.Object);
	}
	else if (MannyMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(MannyMesh.Object);
	}
	static ConstructorHelpers::FClassFinder<UAnimInstance> UnarmedAnimBP(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (UnarmedAnimBP.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(UnarmedAnimBP.Class);
	}
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -BaseCapsuleHalfHeight * BossScale), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetRelativeScale3D(FVector(BossScale));
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = false;
	Movement->MaxWalkSpeed = WalkSpeed;

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));

	BossAudio = CreateDefaultSubobject<UBossAudioComponent>(TEXT("BossAudio"));
	BossAudio->Music = ECombatSound::LastBossMusic;
	BossAudio->MusicVolume = 0.9f;		// 0.6 x 1.5 (user, 2026-12-03)
	BossAudio->StepSound = ECombatSound::HeavyStep;		// boots under the long dress, quiet
	BossAudio->StepDistance = 150.f;
	BossAudio->StepVolume = 0.45f;
	BossAudio->StepPitch = 1.5f;

	SummonAnim = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/LastBoss/Anims/MM_LastBoss_Summon.MM_LastBoss_Summon")));

	Tags.Add(TEXT("LockOnTarget"));
	Tags.Add(TEXT("Enemy"));
}

void ALastBoss::BeginPlay()
{
	Super::BeginPlay();

	// already beaten in the save game: stays gone
	if (const UBossProgressSubsystem* Progress = GetWorld()->GetSubsystem<UBossProgressSubsystem>())
	{
		if (Progress->IsBossDefeated(BossId))
		{
			Destroy();
			return;
		}
	}

	if (!KeepLoaded(SummonAnim.LoadSynchronous()))
	{
		UE_LOG(LogOss_TermProject, Warning, TEXT("'%s': animation %s not found (Tools/import_summon_weapons.py)"), *GetNameSafe(this), *SummonAnim.ToString());
	}

	HomeTransform = GetActorTransform();
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	SetLocomotionRate(true);
	Stats->SetMaxHealth(BossHealth);
	Stats->RestoreAll();
	Stats->OnDeath.AddDynamic(this, &ALastBoss::HandleDeath);
	ASummonedWeapon::bDebugHits = bDebugHits;
}

void ALastBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShowHealthBar(false);
	ClearWeapons();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- helpers

APawn* ALastBoss::GetPlayer() const
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || !Player->CanBeDamaged())
	{
		return nullptr;
	}
	if (const AOss_TermProjectCharacter* PlayerCharacter = Cast<AOss_TermProjectCharacter>(Player))
	{
		if ((PlayerCharacter->GetStats() && PlayerCharacter->GetStats()->IsDead()) || PlayerCharacter->IsResting())
		{
			return nullptr;
		}
	}
	return Player;
}

void ALastBoss::GetPlayerOffset(const APawn* Player, float& OutDistance, float& OutYaw) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Player->GetActorLocation());
	OutDistance = FVector2D(Local.X, Local.Y).Size();
	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
}

void ALastBoss::SetLocomotionRate(bool bLocomotion)
{
	GetMesh()->GlobalAnimRateScale = bLocomotion ? 1.f / FMath::Max(BossScale, 0.1f) : 1.f;
}

void ALastBoss::FaceTowards(const FVector& Location, float DeltaSeconds, float DegreesPerSecond)
{
	FVector Dir = Location - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Dir.Rotation(), DeltaSeconds, DegreesPerSecond));
	}
}

// ---------------------------------------------------------------- AI

void ALastBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State == ELastBossState::Dead)
	{
		return;
	}

	APawn* Player = GetPlayer();
	const float Now = GetWorld()->GetTimeSeconds();

	// phase 2: paint motes keep drifting up around her
	if (bPhaseTwo && State != ELastBossState::Dormant && Now >= NextAuraTime)
	{
		NextAuraTime = Now + 0.3f;
		AHitEffect::SpawnPaintAura(this, this);
	}

	if (State == ELastBossState::Dormant)
	{
		if (Player)
		{
			float Distance, Yaw;
			GetPlayerOffset(Player, Distance, Yaw);
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(LastBossSight), false, this);
			const bool bVisible = !GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation() + FVector(0.f, 0.f, 80.f), Player->GetActorLocation(), ECC_Visibility, Params) || Hit.GetActor() == Player;
			const float Height = FMath::Abs(Player->GetActorLocation().Z - GetActorLocation().Z);
			if (Distance <= AggroRange && Height <= AggroHeight && bVisible)
			{
				Engage();
			}
		}
		return;
	}

	if (!Player)
	{
		if (State == ELastBossState::Approach)
		{
			EnterRecover();
		}
		return;
	}

	float Distance, Yaw;
	GetPlayerOffset(Player, Distance, Yaw);

	switch (State)
	{
	case ELastBossState::Recover:
		FaceTowards(Player->GetActorLocation(), DeltaSeconds, bPhaseTwo ? TurnRate * 1.3f : TurnRate);
		if (Now >= StateEndTime)
		{
			Decide();
		}
		break;

	case ELastBossState::Approach:
		FaceTowards(Player->GetActorLocation(), DeltaSeconds, TurnRate);
		AddMovementInput(GetActorForwardVector());
		if (Distance <= CastRange * 0.8f || Now >= StateEndTime)
		{
			Decide();
		}
		break;

	case ELastBossState::Leap:
		// keeps looking at the player while flying back; lands -> short pause, then casts from afar
		FaceTowards(Player->GetActorLocation(), DeltaSeconds, TurnRate * 1.5f);
		if ((Now > LeapStartTime + 0.25f && !GetCharacterMovement()->IsFalling()) || Now > LeapStartTime + LeapTime + 2.f)
		{
			const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			AHitEffect::SpawnPaintBurst(this, Feet, FVector::UpVector, 1.4f);
			UCombatAudioSubsystem::Play(this, ECombatSound::HeavyStep, Feet, 0.9f, 0.9f);
			EnterRecover(-0.4f);
		}
		break;

	case ELastBossState::Cast:
		// aims the gesture at the player until the hand opens
		if (Now < CastSummonTime)
		{
			FaceTowards(Player->GetActorLocation(), DeltaSeconds, TurnRate * 1.2f);
		}
		break;

	default:
		break;
	}
}

void ALastBoss::Engage()
{
	ShowHealthBar(true);
	BossAudio->StartFight();
	Decide();
}

ELastBossAttack ALastBoss::PickAttack(float Distance) const
{
	struct FOption { ELastBossAttack Attack; float Weight; };
	TArray<FOption, TInlineAllocator<5>> Options;
	if (Distance < CloseRange)
	{
		Options = { {ELastBossAttack::SwordSweep, 0.5f}, {ELastBossAttack::Axe, 0.25f}, {ELastBossAttack::SwordRain, 0.15f}, {ELastBossAttack::Arrows, 0.1f} };
	}
	else if (Distance < 1200.f)
	{
		Options = { {ELastBossAttack::Spear, 0.3f}, {ELastBossAttack::Axe, 0.25f}, {ELastBossAttack::Arrows, 0.2f}, {ELastBossAttack::SwordRain, 0.25f} };
	}
	else
	{
		Options = { {ELastBossAttack::Spear, 0.35f}, {ELastBossAttack::Arrows, 0.35f}, {ELastBossAttack::SwordRain, 0.3f} };
	}

	// no third time in a row
	if (SameAttackCount >= 2)
	{
		Options.RemoveAll([this](const FOption& O) { return O.Attack == LastAttack; });
	}
	float Total = 0.f;
	for (const FOption& O : Options)
	{
		Total += O.Weight;
	}
	float Roll = FMath::FRand() * Total;
	for (const FOption& O : Options)
	{
		Roll -= O.Weight;
		if (Roll <= 0.f)
		{
			return O.Attack;
		}
	}
	return Options.Num() > 0 ? Options.Last().Attack : ELastBossAttack::Spear;
}

void ALastBoss::Decide()
{
	if (State == ELastBossState::Dead)
	{
		return;
	}

	APawn* Player = GetPlayer();
	if (!Player)
	{
		EnterRecover();
		return;
	}

	float Distance, Yaw;
	GetPlayerOffset(Player, Distance, Yaw);

	// too close: sometimes leap far back first
	const float Now = GetWorld()->GetTimeSeconds();
	if (Distance < LeapTriggerRange && Now >= NextLeapTime && FMath::FRand() < LeapChance && TryLeap(Player))
	{
		return;
	}

	if (FMath::Abs(Yaw) > 50.f)
	{
		// turn toward the player first
		EnterRecover();
		StateEndTime = GetWorld()->GetTimeSeconds() + 0.35f;
	}
	else if (Distance > CastRange)
	{
		State = ELastBossState::Approach;
		CurrentAttack = ELastBossAttack::None;
		StateEndTime = GetWorld()->GetTimeSeconds() + 5.f;
		SetLocomotionRate(true);
	}
	else
	{
		StartCast(PickAttack(Distance));
	}
}

void ALastBoss::StartCast(ELastBossAttack Attack)
{
	GetCharacterMovement()->StopMovementImmediately();
	SetLocomotionRate(false);

	const float Rate = PlayRate();
	float Length = FallbackCastLength / Rate;
	UAnimSequenceBase* Sequence = SummonAnim.Get();
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (Sequence && AnimInstance && AnimInstance->PlaySlotAnimationAsDynamicMontage(Sequence, SlotName, 0.2f, 0.25f, Rate))
	{
		Length = Sequence->GetPlayLength() / Rate;
	}

	State = ELastBossState::Cast;
	CurrentAttack = Attack;
	SameAttackCount = (Attack == LastAttack) ? SameAttackCount + 1 : 1;
	LastAttack = Attack;

	const float Now = GetWorld()->GetTimeSeconds();
	CastStartTime = Now;
	CastSummonTime = Now + Length * SummonFraction;

	// magic gathering in the hand; the sound peaks at 0.85 s -> pitched so the peak lands on the summon
	const float ToSummon = FMath::Max(Length * SummonFraction, 0.05f);
	UCombatAudioSubsystem::Play(this, ECombatSound::SummonCast, GetMesh()->GetSocketLocation(TEXT("hand_r")), 1.3f,
		FMath::Clamp(0.85f / ToSummon, 0.6f, 1.6f));
	StopGather();
	GatherFX = AHitEffect::SpawnPaintGather(this, GetMesh(), TEXT("hand_r"), ToSummon);

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.SetTimer(SummonTimer, this, &ALastBoss::SummonWeapons, FMath::Max(Length * SummonFraction, 0.05f), false);
	Timers.SetTimer(CastEndTimer, this, &ALastBoss::EndCast, FMath::Max(Length - 0.2f, 0.1f), false);
}

ASummonedWeapon* ALastBoss::SpawnWeapon(APawn* Player, const FSummonSpec& Spec)
{
	ASummonedWeapon::bDebugHits = bDebugHits;
	ASummonedWeapon* Weapon = ASummonedWeapon::Summon(this, Player, Spec);
	if (Weapon)
	{
		Weapons.RemoveAll([](const TWeakObjectPtr<ASummonedWeapon>& W) { return !W.IsValid(); });
		Weapons.Add(Weapon);
	}
	return Weapon;
}

void ALastBoss::SummonWeapons()
{
	APawn* Player = GetPlayer();
	if (!Player || State != ELastBossState::Cast)
	{
		return;
	}

	const FVector Loc = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	const FVector Up = FVector::UpVector;
	const float FeetZ = Loc.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector PlayerLoc = Player->GetActorLocation();
	float PlayerFeetZ = PlayerLoc.Z;
	if (const ACharacter* PlayerChar = Cast<ACharacter>(Player))
	{
		PlayerFeetZ -= PlayerChar->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	const FVector ToPlayer = FVector(PlayerLoc.X - Loc.X, PlayerLoc.Y - Loc.Y, 0.f).GetSafeNormal();

	// the gathered paint bursts out of the open hand
	StopGather();
	AHitEffect::SpawnPaintBurst(this, GetMesh()->GetSocketLocation(TEXT("hand_r")), Fwd + Up * 0.3f, bPhaseTwo ? 1.3f : 1.f);

	FSummonSpec Spec;
	Spec.Speed = PlayRate();

	switch (CurrentAttack)
	{
	case ELastBossAttack::SwordSweep:
	{
		Spec.Move = ESummonMove::SwordSweep;
		Spec.Origin = FVector(Loc.X, Loc.Y, FeetZ + SweepHeight) + Fwd * 60.f;
		Spec.Direction = Fwd;
		Spec.Damage = SweepDamage;
		Spec.Scale = SwordScale;
		SpawnWeapon(Player, Spec);
		if (bPhaseTwo)
		{
			// a second sword answers from the other side
			Spec.bMirror = true;
			Spec.Delay = 0.5f;
			Spec.Origin.Z += 15.f;
			SpawnWeapon(Player, Spec);
		}
		break;
	}

	case ELastBossAttack::SwordRain:
	{
		Spec.Move = ESummonMove::SwordRain;
		Spec.Damage = RainDamage;
		Spec.Scale = SwordScale;
		const int32 Count = bPhaseTwo ? RainCountPhaseTwo : RainCount;
		TArray<FVector> Points;
		// the first one where the player will be, the rest scattered around them (not on top of each other)
		Points.Add(FVector(PlayerLoc.X, PlayerLoc.Y, PlayerFeetZ) + FVector(Player->GetVelocity().X, Player->GetVelocity().Y, 0.f) * 0.35f);
		for (int32 Try = 0; Points.Num() < Count && Try < 60; ++Try)
		{
			const FVector P = FVector(PlayerLoc.X, PlayerLoc.Y, PlayerFeetZ) +
				FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(130.f, RainSpread);
			bool bFree = true;
			for (const FVector& Q : Points)
			{
				bFree &= FVector::Dist2D(P, Q) > 210.f * SwordScale;
			}
			if (bFree)
			{
				Points.Add(P);
			}
		}
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			Spec.Origin = Points[i];
			Spec.Delay = i * 0.18f;
			SpawnWeapon(Player, Spec);
		}
		break;
	}

	case ELastBossAttack::Spear:
	{
		Spec.Move = ESummonMove::SpearThrust;
		Spec.Damage = SpearDamage;
		Spec.Scale = SpearScale;
		Spec.Origin = Loc + Right * 150.f + Up * 40.f;
		Spec.Direction = PlayerLoc - Spec.Origin;
		SpawnWeapon(Player, Spec);
		if (bPhaseTwo)
		{
			Spec.Origin = Loc - Right * 150.f + Up * 40.f;
			Spec.Direction = PlayerLoc - Spec.Origin;
			Spec.Delay = 0.45f;
			SpawnWeapon(Player, Spec);
		}
		break;
	}

	case ELastBossAttack::Axe:
	{
		Spec.Move = ESummonMove::AxeChop;
		Spec.Damage = AxeDamage;
		Spec.Scale = AxeScale;
		Spec.Origin = FVector(PlayerLoc.X, PlayerLoc.Y, PlayerFeetZ);
		Spec.Direction = ToPlayer.IsNearlyZero() ? Fwd : ToPlayer;
		SpawnWeapon(Player, Spec);
		break;
	}

	case ELastBossAttack::Arrows:
	{
		Spec.Move = ESummonMove::Arrow;
		Spec.Damage = ArrowDamage;
		Spec.Scale = ArrowScale;
		const FVector Hand = GetMesh()->DoesSocketExist(TEXT("hand_r")) ? GetMesh()->GetSocketLocation(TEXT("hand_r")) : Loc + Fwd * 60.f + Up * 50.f;
		Spec.Origin = Hand + Fwd * 40.f;
		TArray<FVector> Dirs = { Up * 0.95f + Fwd * 0.3f, -Right * 0.9f + Up * 0.35f + Fwd * 0.15f, Right * 0.9f + Up * 0.35f + Fwd * 0.15f };
		if (bPhaseTwo)
		{
			Dirs.Add(-Right * 0.6f + Up * 0.75f + Fwd * 0.2f);
			Dirs.Add(Right * 0.6f + Up * 0.75f + Fwd * 0.2f);
		}
		for (int32 i = 0; i < Dirs.Num(); ++i)
		{
			Spec.Direction = Dirs[i].GetSafeNormal();
			Spec.Delay = i * 0.12f;
			SpawnWeapon(Player, Spec);
		}
		break;
	}

	default:
		break;
	}
}

void ALastBoss::EndCast()
{
	const ELastBossAttack Finished = CurrentAttack;
	CurrentAttack = ELastBossAttack::None;
	// long volleys need a little more room before the next cast
	const float Extra = (Finished == ELastBossAttack::SwordRain) ? 0.6f : (Finished == ELastBossAttack::Arrows || Finished == ELastBossAttack::Axe) ? 0.3f : 0.f;
	EnterRecover(Extra);
}

void ALastBoss::EnterRecover(float Extra)
{
	State = ELastBossState::Recover;
	CurrentAttack = ELastBossAttack::None;
	SetLocomotionRate(true);
	const float Scale = bPhaseTwo ? PhaseTwoRecoverScale : 1.f;
	StateEndTime = GetWorld()->GetTimeSeconds() + (FMath::FRandRange(RecoverTime.X, FMath::Max(RecoverTime.X, RecoverTime.Y)) + Extra) * Scale;
}

bool ALastBoss::TryLeap(const APawn* Player)
{
	UWorld* World = GetWorld();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector From = GetActorLocation();
	const float FloorZ = From.Z - HalfHeight;

	FVector Away = From - Player->GetActorLocation();
	Away.Z = 0.f;
	Away = Away.IsNearlyZero() ? -GetActorForwardVector() : Away.GetSafeNormal();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(LastBossLeap), false, this);
	Params.AddIgnoredActor(Player);

	// straight back first, then turned more and more to the sides
	for (const float Angle : { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f })
	{
		const FVector Dir = Away.RotateAngleAxis(Angle, FVector::UpVector);
		for (const float Scale : { 1.f, 0.7f })
		{
			const FVector Target = From + Dir * LeapDistance * Scale;
			// ground at the landing spot, about as high as here
			FHitResult Ground;
			if (!World->LineTraceSingleByChannel(Ground, Target + FVector(0.f, 0.f, 400.f), Target - FVector(0.f, 0.f, 800.f), ECC_WorldStatic, Params)
				|| FMath::Abs(Ground.ImpactPoint.Z - FloorZ) > 250.f || Ground.ImpactNormal.Z < 0.7f)
			{
				continue;
			}
			const FVector Land = Ground.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 2.f);
			// nothing in the way (sweep a bit above the ground; the arc goes higher)
			if (World->SweepTestByChannel(From + FVector(0.f, 0.f, 60.f), Land + FVector(0.f, 0.f, 60.f), FQuat::Identity, ECC_Pawn,
				FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
			{
				continue;
			}

			// ballistic launch that lands on Land after LeapTime
			const float G = FMath::Abs(GetCharacterMovement()->GetGravityZ());
			const float T = LeapTime * Scale * 0.85f + LeapTime * 0.15f;
			const FVector Delta = Land - From;
			const FVector Velocity(Delta.X / T, Delta.Y / T, (Delta.Z + 0.5f * G * T * T) / T);

			GetCharacterMovement()->StopMovementImmediately();
			SetLocomotionRate(true);
			State = ELastBossState::Leap;
			CurrentAttack = ELastBossAttack::None;
			LeapStartTime = World->GetTimeSeconds();
			NextLeapTime = LeapStartTime + LeapCooldown;
			LaunchCharacter(Velocity, true, true);

			const FVector Feet = From - FVector(0.f, 0.f, HalfHeight);
			AHitEffect::SpawnPaintBurst(this, Feet, FVector::UpVector, 1.2f);
			UCombatAudioSubsystem::Play(this, ECombatSound::HeavyStep, Feet, 0.8f, 1.1f);
			return true;
		}
	}
	// no room: try again a little later
	NextLeapTime = World->GetTimeSeconds() + 1.5f;
	return false;
}

void ALastBoss::StopGather()
{
	if (GatherFX.IsValid())
	{
		GatherFX->Destroy();
	}
	GatherFX.Reset();
}

void ALastBoss::ClearWeapons()
{
	StopGather();
	for (const TWeakObjectPtr<ASummonedWeapon>& W : Weapons)
	{
		if (W.IsValid())
		{
			W->Vanish();
		}
	}
	Weapons.Reset();
}

// ---------------------------------------------------------------- damage / death / reset

float ALastBoss::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (Damage <= 0.f || State == ELastBossState::Dead)
	{
		return 0.f;
	}

	// a boss doesn't flinch; hitting it wakes it up
	if (State == ELastBossState::Dormant)
	{
		Engage();
	}

	const float Taken = Stats->ApplyDamage(Damage, DamageCauser);

	if (!bPhaseTwo && !Stats->IsDead() && Stats->GetHealth() <= Stats->GetMaxHealth() * PhaseTwoHealth)
	{
		bPhaseTwo = true;
	}
	return Taken;
}

void ALastBoss::HandleDeath(AActor* DamageCauser)
{
	State = ELastBossState::Dead;
	BossAudio->EndFight(true);
	if (UBossProgressSubsystem* Progress = GetWorld()->GetSubsystem<UBossProgressSubsystem>())
	{
		Progress->NotifyBossDefeated(BossId);
	}
	CurrentAttack = ELastBossAttack::None;
	SetLocomotionRate(false);

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(SummonTimer);
	Timers.ClearTimer(CastEndTimer);
	ClearWeapons();
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.2f);
	}

	if (AOss_TermProjectCharacter* Player = Cast<AOss_TermProjectCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Player->AddSouls(SoulReward);
	}

	ShowHealthBar(false);
	Tags.Remove(TEXT("LockOnTarget"));
	if (AController* AI = GetController())
	{
		AI->UnPossess();
	}

	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// she comes apart into paint (bosses stay dead)
	AHitEffect::SpawnPaintDissolve(this, this);
	UCombatAudioSubsystem::Play(this, ECombatSound::DeathPoof, GetActorLocation(), 1.2f, 0.8f);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);

	HUDBanner::ShowImage(this, TEXT("PainterSlayed"), 90.f, NSLOCTEXT("LastBoss", "Slayed", "PAINTER IS SLAYED"), FLinearColor(1.f, 0.78f, 0.32f), 5.f);

	// the way back appears where she fell (ending, RealWorldPortal)
	const FVector PortalAt = GetActorLocation();
	TWeakObjectPtr<UWorld> WeakWorld(GetWorld());
	FTimerHandle PortalTimer;
	Timers.SetTimer(PortalTimer, FTimerDelegate::CreateLambda([WeakWorld, PortalAt]()
	{
		if (UWorld* World = WeakWorld.Get())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			World->SpawnActor<ARealWorldPortal>(ARealWorldPortal::StaticClass(), PortalAt, FRotator::ZeroRotator, Params);
		}
	}), PortalDelay, false);
	UE_LOG(LogOss_TermProject, Log, TEXT("'%s' defeated"), *GetNameSafe(this));
}

void ALastBoss::ResetBoss()
{
	if (State == ELastBossState::Dead)
	{
		return;
	}

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(SummonTimer);
	Timers.ClearTimer(CastEndTimer);
	ClearWeapons();
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.f);
	}

	TeleportTo(HomeTransform.GetLocation(), HomeTransform.Rotator(), false, true);
	GetCharacterMovement()->StopMovementImmediately();

	Stats->RestoreAll();
	bPhaseTwo = false;
	BossAudio->EndFight(false);
	CurrentAttack = ELastBossAttack::None;
	LastAttack = ELastBossAttack::None;
	SameAttackCount = 0;
	State = ELastBossState::Dormant;
	SetLocomotionRate(true);
	ShowHealthBar(false);
}

// ---------------------------------------------------------------- boss health bar (bottom of the screen)

void ALastBoss::ShowHealthBar(bool bShow)
{
	if (bShow)
	{
		BossHealthBar::Show(GetWorld(), HealthBar, BossName, Stats);
	}
	else
	{
		BossHealthBar::Hide(GetWorld(), HealthBar);
	}
}
