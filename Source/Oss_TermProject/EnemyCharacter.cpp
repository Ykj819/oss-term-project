// Basic Soulslike melee enemy: notices the player, walks up, attacks with a readable wind-up, flinches when hit, dies

#include "EnemyCharacter.h"
#include "KeepLoaded.h"
#include "StatsComponent.h"
#include "MeleeHitComponent.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "Oss_TermProjectCharacter.h"
#include "WolfBoss.h"
#include "FishmanBoss.h"
#include "LastBoss.h"
#include "TreeBoss.h"
#include "DeathSmoke.h"

namespace
{
	const FName EnemySlot = TEXT("DefaultSlot");
}

AEnemyCharacter::AEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// the player's camera boom must not pull in when an enemy passes between it and the player
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// AI
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = ChaseSpeed;

	// plush teddy bear on the mannequin skeleton (same anim blueprint as the player;
	// made by Export/Blender/scripts/characters/gen_plush_enemies.py, imported by Tools/import_enemy_designs.py)
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BearMesh(TEXT("/Game/Characters/Enemies/Meshes/SKM_PlushBear.SKM_PlushBear"));
	if (BearMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(BearMesh.Object);
	}
	static ConstructorHelpers::FClassFinder<UAnimInstance> UnarmedAnimBP(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (UnarmedAnimBP.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(UnarmedAnimBP.Class);
	}
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));

	AttackAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"))));
	AttackAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"))));
	HeavyAttackAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack")));
	HitReactAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01")));

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));

	MeleeHit = CreateDefaultSubobject<UMeleeHitComponent>(TEXT("MeleeHit"));
	MeleeHit->IgnoreTags.Add(TEXT("Enemy"));
	// plush brawler: a slightly deeper fist whoosh than the player's (the hit on the player is the player's own sound)
	SetSwingSound(ECombatSound::SwingFist, 0.85f, 1.f);

	// health bar
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeBarPart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetHiddenInGame(true);
		// absolute transform = world origin until the first tick moves it, so keep it out of the editor viewport
		Part->SetVisibility(false);
		if (CubeMesh.Succeeded())
		{
			Part->SetStaticMesh(CubeMesh.Object);
		}
		return Part;
	};
	HealthBarBack = MakeBarPart(TEXT("HealthBarBack"));
	HealthBarFill = MakeBarPart(TEXT("HealthBarFill"));

	// lock-on target, and other enemies' attacks ignore it
	Tags.Add(TEXT("LockOnTarget"));
	Tags.Add(TEXT("Enemy"));
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
	Stats->OnDeath.AddDynamic(this, &AEnemyCharacter::HandleDeath);

	// remembered for ResetEnemy
	HomeTransform = GetActorTransform();
	MeshRelativeTransform = GetMesh()->GetRelativeTransform();
	MeshCollisionProfile = GetMesh()->GetCollisionProfileName();
	CapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();

	for (TSoftObjectPtr<UAnimSequenceBase>& Anim : AttackAnimations)
	{
		KeepLoaded(Anim.LoadSynchronous());
	}
	KeepLoaded(HeavyAttackAnimation.LoadSynchronous());
	KeepLoaded(HitReactAnimation.LoadSynchronous());

	// shown/hidden in game through bHiddenInGame (UpdateHealthBar)
	HealthBarBack->SetVisibility(true);
	HealthBarFill->SetVisibility(true);

	if (UMaterialInstanceDynamic* MID = HealthBarBack->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.02f));
	}
	if (UMaterialInstanceDynamic* MID = HealthBarFill->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.05f, 0.05f));
	}

	if (bTintBody)
	{
		for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
		{
			if (UMaterialInstanceDynamic* MID = GetMesh()->CreateDynamicMaterialInstance(i))
			{
				MID->SetVectorParameterValue(TEXT("Paint Tint"), BodyTint);
			}
		}
	}
}

void AEnemyCharacter::PlayFootstep(FName FootBone, float VolumeScale)
{
	if (State == EEnemyState::Dead || IsHidden() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}
	// soft padded thump only (the player's surface sets have grit / rattle the plush enemies shouldn't make); louder running
	const float Run = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 600.f), FVector2D(0.7f, 1.f), GetVelocity().Size2D());
	const FVector Foot = GetMesh()->GetBoneIndex(FootBone) != INDEX_NONE ? GetMesh()->GetBoneLocation(FootBone)
		: GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UCombatAudioSubsystem::Play(this, ECombatSound::EnemyStep, Foot, FootstepVolume * VolumeScale * Run, FootstepPitch);
}

void AEnemyCharacter::SetSwingSound(ECombatSound Sound, float Pitch, float Volume)
{
	MeleeHit->SwingSound = Sound;
	MeleeHit->SwingPitch = Pitch;
	MeleeHit->SwingVolume = Volume;
}

APawn* AEnemyCharacter::GetPlayer() const
{
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || !Player->CanBeDamaged())
	{
		return nullptr;
	}

	// ignore a dead player
	if (const UStatsComponent* PlayerStats = Player->FindComponentByClass<UStatsComponent>())
	{
		if (PlayerStats->IsDead())
		{
			return nullptr;
		}
	}

	// leave the player alone while they sit at a bonfire
	if (const AOss_TermProjectCharacter* PlayerCharacter = Cast<AOss_TermProjectCharacter>(Player))
	{
		if (PlayerCharacter->IsResting())
		{
			return nullptr;
		}
	}
	return Player;
}

bool AEnemyCharacter::CanSee(const APawn* Player) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemySight), false, this);
	FHitResult Hit;
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, BaseEyeHeight);
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Player->GetActorLocation(), ECC_Visibility, Params) || Hit.GetActor() == Player;
}

void AEnemyCharacter::FaceTowards(const FVector& Location, float DeltaSeconds, float Speed)
{
	FVector Dir = Location - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Dir.Rotation(), DeltaSeconds, Speed));
	}
}

void AEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateHealthBar();

	if (State == EEnemyState::Dead || State == EEnemyState::Stagger)
	{
		return;
	}

	APawn* Player = GetPlayer();
	if (!Player)
	{
		if (State == EEnemyState::Chase)
		{
			State = EEnemyState::Idle;
		}
		return;
	}

	const float Distance = FVector::Dist2D(GetActorLocation(), Player->GetActorLocation());
	const float Now = GetWorld()->GetTimeSeconds();

	if (State == EEnemyState::Idle)
	{
		if (Distance <= SightRange && CanSee(Player))
		{
			State = EEnemyState::Chase;
			NextAttackTime = Now + FirstAttackDelay;
		}
		return;
	}

	TickCombat(Player, Distance, Now, DeltaSeconds);
}

void AEnemyCharacter::TickCombat(APawn* Player, float Distance, float Now, float DeltaSeconds)
{
	switch (State)
	{
	case EEnemyState::Chase:
		if (Distance > LoseSightRange)
		{
			State = EEnemyState::Idle;
			break;
		}
		if (Distance <= AttackRange)
		{
			// in reach: square up, attack when the cooldown is over
			FaceTowards(Player->GetActorLocation(), DeltaSeconds, 8.f);
			if (Now >= NextAttackTime)
			{
				StartAttack();
			}
		}
		else
		{
			// walk straight at the player (no navmesh needed for open arenas)
			FVector Dir = Player->GetActorLocation() - GetActorLocation();
			Dir.Z = 0.f;
			AddMovementInput(Dir.GetSafeNormal());
		}
		break;

	case EEnemyState::Attack:
		// track the player during the wind-up, then commit to the swing direction so it can be dodged
		if (Now - AttackStartTime <= CurrentAttackDuration * AttackTrackingFraction)
		{
			FaceTowards(Player->GetActorLocation(), DeltaSeconds, 6.f);
		}
		break;

	default:
		break;
	}
}

void AEnemyCharacter::StartAttack()
{
	const bool bHeavy = !HeavyAttackAnimation.IsNull() && FMath::FRand() < HeavyAttackChance;
	UAnimSequenceBase* Anim = bHeavy ? HeavyAttackAnimation.Get() : (AttackAnimations.Num() > 0 ? AttackAnimations[FMath::RandRange(0, AttackAnimations.Num() - 1)].Get() : nullptr);
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!Anim || !AnimInstance)
	{
		NextAttackTime = GetWorld()->GetTimeSeconds() + 1.f;
		return;
	}

	const float PlayRate = FMath::Max(AttackPlayRate, 0.1f);
	const float BlendOut = 0.2f;
	if (!AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, EnemySlot, 0.15f, BlendOut, PlayRate))
	{
		NextAttackTime = GetWorld()->GetTimeSeconds() + 1.f;
		return;
	}

	State = EEnemyState::Attack;
	AttackStartTime = GetWorld()->GetTimeSeconds();
	CurrentAttackDuration = Anim->GetPlayLength() / PlayRate;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// both fists can hit during the window
	TArray<FMeleeHitShape> Shapes;
	for (const TCHAR* Bone : { TEXT("hand_r"), TEXT("hand_l") })
	{
		FMeleeHitShape Shape;
		Shape.Component = GetMesh();
		Shape.Socket = Bone;
		Shape.Radius = FistRadius;
		Shapes.Add(Shape);
	}

	const FVector2D Window = bHeavy ? HeavyAttackHitWindow : AttackHitWindow;
	const float Damage = bHeavy ? HeavyAttackDamage : AttackDamage;
	MeleeHit->EndHitWindow();
	// fist attacks: the charged punch gets a bigger whoosh
	SetSwingSound(bHeavy ? ECombatSound::SwingHeavy : ECombatSound::SwingFist, bHeavy ? 1.15f : 0.85f, bHeavy ? 1.1f : 1.f);
	GetWorldTimerManager().SetTimer(HitWindowStartTimer, FTimerDelegate::CreateWeakLambda(this, [this, Shapes, Damage]()
	{
		MeleeHit->BeginHitWindow(Shapes, Damage);
	}), FMath::Max(CurrentAttackDuration * Window.X, 0.01f), false);
	GetWorldTimerManager().SetTimer(HitWindowEndTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		MeleeHit->EndHitWindow();
	}), FMath::Max(CurrentAttackDuration * Window.Y, 0.02f), false);
	GetWorldTimerManager().SetTimer(AttackEndTimer, this, &AEnemyCharacter::EndAttack, FMath::Max(CurrentAttackDuration - BlendOut, 0.1f), false);
}

void AEnemyCharacter::EndAttack()
{
	MeleeHit->EndHitWindow();
	GetCharacterMovement()->bOrientRotationToMovement = true;
	NextAttackTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(AttackCooldown.X, FMath::Max(AttackCooldown.X, AttackCooldown.Y));
	if (State == EEnemyState::Attack)
	{
		State = EEnemyState::Chase;
	}
}

void AEnemyCharacter::CancelAttack()
{
	GetWorldTimerManager().ClearTimer(AttackEndTimer);
	GetWorldTimerManager().ClearTimer(HitWindowStartTimer);
	GetWorldTimerManager().ClearTimer(HitWindowEndTimer);
	MeleeHit->EndHitWindow();
	GetCharacterMovement()->bOrientRotationToMovement = true;
}

float AEnemyCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (Damage <= 0.f || State == EEnemyState::Dead)
	{
		return 0.f;
	}

	const float Taken = Stats->ApplyDamage(Damage, DamageCauser);
	if (State == EEnemyState::Dead || !bFlinchOnHit)
	{
		return Taken;
	}

	// flinch: interrupts the attack
	CancelAttack();
	State = EEnemyState::Stagger;
	GetCharacterMovement()->StopMovementImmediately();
	if (DamageCauser)
	{
		FVector Dir = DamageCauser->GetActorLocation() - GetActorLocation();
		Dir.Z = 0.f;
		if (!Dir.IsNearlyZero())
		{
			SetActorRotation(Dir.Rotation());
		}
	}

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (UAnimSequenceBase* Anim = HitReactAnimation.Get())
	{
		if (AnimInstance)
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, EnemySlot, 0.05f, 0.2f);
		}
	}
	else if (AnimInstance)
	{
		AnimInstance->StopSlotAnimation(0.1f, EnemySlot);
	}

	GetWorldTimerManager().SetTimer(StaggerTimer, this, &AEnemyCharacter::EndStagger, FMath::Max(HitStaggerTime, 0.01f), false);
	return Taken;
}

void AEnemyCharacter::EndStagger()
{
	if (State != EEnemyState::Stagger)
	{
		return;
	}

	// being hit always makes it fight back
	State = EEnemyState::Chase;
	NextAttackTime = FMath::Max(NextAttackTime, GetWorld()->GetTimeSeconds() + 0.3f);
}

void AEnemyCharacter::HandleDeath(AActor* DamageCauser)
{
	State = EEnemyState::Dead;
	CancelAttack();

	// souls straight to the player
	if (AOss_TermProjectCharacter* Player = Cast<AOss_TermProjectCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Player->AddSouls(SoulReward);
	}
	GetWorldTimerManager().ClearTimer(StaggerTimer);

	// no longer a target
	Tags.Remove(TEXT("LockOnTarget"));
	HealthBarBack->SetHiddenInGame(true);
	HealthBarFill->SetHiddenInGame(true);

	if (AController* AI = GetController())
	{
		SavedController = AI;
		AI->UnPossess();
	}

	// gone in a puff of white smoke; kept (hidden) instead of destroyed, so a bonfire rest can bring it back
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ADeathSmoke::Poof(this);
}

void AEnemyCharacter::HideCorpse()
{
	GetMesh()->SetSimulatePhysics(false);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorHiddenInGame(true);
}

void AEnemyCharacter::ResetEnemy()
{
	FTimerManager& Timers = GetWorldTimerManager();
	CancelAttack();
	Timers.ClearTimer(StaggerTimer);
	Timers.ClearTimer(CorpseTimer);

	// un-ragdoll: physics off, mesh back under the capsule
	USkeletalMeshComponent* SkelMesh = GetMesh();
	SkelMesh->SetSimulatePhysics(false);
	SkelMesh->SetAllBodiesSimulatePhysics(false);
	SkelMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	SkelMesh->SetRelativeTransform(MeshRelativeTransform);
	SkelMesh->SetCollisionProfileName(MeshCollisionProfile);
	SkelMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	if (UAnimInstance* AnimInstance = SkelMesh->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.f);
	}
	GetCapsuleComponent()->SetCollisionEnabled(CapsuleCollision);
	SetActorHiddenInGame(false);

	// home
	TeleportTo(HomeTransform.GetLocation(), HomeTransform.Rotator(), false, true);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Walking);
	Movement->bOrientRotationToMovement = true;
	Movement->MaxWalkSpeed = ChaseSpeed;

	// alive and unaware again
	Stats->RestoreAll();
	State = EEnemyState::Idle;
	NextAttackTime = 0.f;
	Tags.AddUnique(TEXT("LockOnTarget"));

	if (!GetController())
	{
		if (SavedController)
		{
			SavedController->Possess(this);
		}
		else
		{
			SpawnDefaultController();
		}
	}
}

void AEnemyCharacter::ResetAllEnemies(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
	{
		It->ResetEnemy();
	}

	// bosses go back to their arena and heal (unless already defeated)
	for (TActorIterator<AWolfBoss> It(World); It; ++It)
	{
		It->ResetBoss();
	}
	for (TActorIterator<AFishmanBoss> It(World); It; ++It)
	{
		It->ResetBoss();
	}
	for (TActorIterator<ATreeBoss> It(World); It; ++It)
	{
		It->ResetBoss();
	}
	for (TActorIterator<ALastBoss> It(World); It; ++It)
	{
		It->ResetBoss();
	}
}

bool AEnemyCharacter::GetHealthBarInfo(FVector& OutCenter, float& OutWidth, float& OutFraction) const
{
	if (State == EEnemyState::Dead || IsHidden() || !Stats || Stats->GetMaxHealth() <= 0.f || Stats->GetHealth() >= Stats->GetMaxHealth())
	{
		return false;
	}
	OutCenter = GetActorLocation() + FVector(0.f, 0.f, HealthBarHeight);
	OutWidth = HealthBarSize.X;
	OutFraction = FMath::Clamp(Stats->GetHealth() / Stats->GetMaxHealth(), 0.f, 1.f);
	return true;
}

void AEnemyCharacter::UpdateHealthBar()
{
	// the bar is drawn on the screen by EnemyHealthBars (hand-drawn paint); the old 3D cube bar stays hidden
	const bool bShow = false;
	HealthBarBack->SetHiddenInGame(!bShow);
	HealthBarFill->SetHiddenInGame(!bShow);
	if (!bShow)
	{
		return;
	}

	APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Center = GetActorLocation() + FVector(0.f, 0.f, HealthBarHeight);
	const FVector ToCamera = Camera ? (Camera->GetCameraLocation() - Center) : -GetActorForwardVector();
	const FRotator Facing(0.f, ToCamera.Rotation().Yaw, 0.f);
	const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);

	const float Pct = FMath::Clamp(Stats->GetHealth() / Stats->GetMaxHealth(), 0.f, 1.f);
	const float Width = HealthBarSize.X;
	const float Height = HealthBarSize.Y;

	// engine cube is 100cm: X = depth (toward the camera), Y = width, Z = height
	HealthBarBack->SetWorldLocationAndRotation(Center, Facing);
	HealthBarBack->SetWorldScale3D(FVector(0.01f, (Width + 2.f) / 100.f, (Height + 2.f) / 100.f));

	// fill stays anchored at the left end as seen from the camera (the facing frame's +Y is the viewer's left)
	const float FillWidth = FMath::Max(Width * Pct, 0.01f);
	const FVector FillCenter = Center + Right * (Width - FillWidth) * 0.5f + Facing.Vector() * 1.f;
	HealthBarFill->SetWorldLocationAndRotation(FillCenter, Facing);
	HealthBarFill->SetWorldScale3D(FVector(0.01f, FillWidth / 100.f, Height / 100.f));
}
