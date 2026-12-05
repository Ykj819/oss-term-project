// Copyright Epic Games, Inc. All Rights Reserved.

#include "Oss_TermProjectCharacter.h"
#include "KeepLoaded.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/RootMotionSource.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSequence.h"
#include "Curves/CurveFloat.h"
#include "TimerManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Oss_TermProject.h"
#include "EngineUtils.h"
#include "InteractionComponent.h"
#include "StatsComponent.h"
#include "MeleeHitComponent.h"
#include "CombatFXComponent.h"
#include "HitEffect.h"
#include "CombatAudio.h"
#include "AmbienceComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "GameFramework/DamageType.h"
#include "PlayerStatsOverlay.h"
#include "HUDBanner.h"
#include "HandDrawnUI.h"
#include "EnemyHealthBars.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/Layout/SBorder.h"
#include "PauseMenuWidget.h"
#include "GameOptions.h"
#include "Engine/GameViewportClient.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Bonfire.h"
#include "SoulDrop.h"
#include "LevelUpMenuWidget.h"
#include "EnemyCharacter.h"
#include "EnemyLeech.h"
#include "LockOnWidget.h"
#include "DeathSmoke.h"
#include "Materials/MaterialParameterCollection.h"
#include "Camera/PlayerCameraManager.h"
#include "SoulsSaveGame.h"
#include "TitleScreenWidget.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarFootstepDebug(TEXT("Footstep.Debug"), 0,
	TEXT("1 = print the surface (physical material) of every player footstep on screen"));
#include "Kismet/KismetSystemLibrary.h"
#include "BossProgressSubsystem.h"
#include "Containers/Ticker.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace
{
	// Controls guide shown when a NEW GAME starts (user, 2026-12-06); E closes it (DoInteract). Game keeps running.
	TWeakPtr<SWidget> GControlsGuide;
	TWeakObjectPtr<UGameViewportClient> GControlsGuideViewport;

	void ShowControlsGuide(UWorld* World)
	{
		UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		if (!Viewport || GControlsGuide.IsValid())
		{
			return;
		}
		static const TCHAR* Rows[][2] = {
			{ TEXT("W A S D"), TEXT("\uC774\uB3D9") },
			{ TEXT("\uB9C8\uC6B0\uC2A4"), TEXT("\uCE74\uBA54\uB77C") },
			{ TEXT("Shift (\uB204\uB974\uACE0 \uC788\uAE30)"), TEXT("\uB2EC\uB9AC\uAE30") },
			{ TEXT("\uC88C\uD074\uB9AD"), TEXT("\uC57D\uACF5\uACA9") },
			{ TEXT("Shift + \uC88C\uD074\uB9AD"), TEXT("\uAC15\uACF5\uACA9") },
			{ TEXT("\uC6B0\uD074\uB9AD (\uB204\uB974\uACE0 \uC788\uAE30)"), TEXT("\uB9C9\uAE30") },
			{ TEXT("Space"), TEXT("\uAD6C\uB974\uAE30") },
			{ TEXT("Q"), TEXT("\uB77D\uC628") },
			{ TEXT("E"), TEXT("\uC0C1\uD638\uC791\uC6A9 (\uD654\uD1B3\uBD88, NPC)") },
			{ TEXT("R"), TEXT("\uBB3C\uC57D \uB9C8\uC2DC\uAE30") },
			{ TEXT("Esc / P"), TEXT("\uC77C\uC2DC\uC815\uC9C0 \uBA54\uB274") },
		};
		const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 20);
		const FSlateFontInfo KeyFont = FCoreStyle::GetDefaultFontStyle("Bold", 14);
		const FSlateFontInfo TextFont = FCoreStyle::GetDefaultFontStyle("Regular", 14);
		const FLinearColor KeyColor(1.f, 0.82f, 0.45f);

		TSharedRef<SGridPanel> Grid = SNew(SGridPanel);
		for (int32 i = 0; i < UE_ARRAY_COUNT(Rows); ++i)
		{
			Grid->AddSlot(0, i).Padding(FMargin(0.f, 4.f, 36.f, 4.f))
			[
				SNew(STextBlock).Text(FText::FromString(Rows[i][0])).Font(KeyFont).ColorAndOpacity(KeyColor)
			];
			Grid->AddSlot(1, i).Padding(FMargin(0.f, 4.f))
			[
				SNew(STextBlock).Text(FText::FromString(Rows[i][1])).Font(TextFont).ColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.92f))
			];
		}

		// opaque black panel (user)
		static const FSlateRoundedBoxBrush Panel(FLinearColor::Black, 14.f);
		TSharedRef<SWidget> Widget = SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SBorder)
				.BorderImage(&Panel)
				.Padding(FMargin(40.f, 26.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 16.f)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("\uC870\uC791\uBC95"))).Font(TitleFont).ColorAndOpacity(FLinearColor::White)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Grid
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 20.f, 0.f, 0.f)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("[E] \uB2EB\uAE30"))).Font(TextFont).ColorAndOpacity(FLinearColor(0.65f, 0.65f, 0.65f))
					]
				]
			];
		Viewport->AddViewportWidgetContent(Widget, 40);
		GControlsGuide = Widget;
		GControlsGuideViewport = Viewport;
	}

	/** Removes the guide; true if it was open */
	bool CloseControlsGuide()
	{
		TSharedPtr<SWidget> Widget = GControlsGuide.Pin();
		GControlsGuide.Reset();
		if (!Widget.IsValid())
		{
			return false;
		}
		if (UGameViewportClient* Viewport = GControlsGuideViewport.Get())
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
		return true;
	}

	// Small "Save.." note in the top right corner after a bonfire save (user, 2026-12-06): fades in, holds, fades out
	// on real time (works while paused), then removes itself. A second save restarts it.
	void ShowSaveIndicator(UWorld* World)
	{
		UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		if (!Viewport)
		{
			return;
		}
		static TWeakPtr<SWidget> Current;
		static TWeakObjectPtr<UGameViewportClient> CurrentViewport;
		if (TSharedPtr<SWidget> Old = Current.Pin())
		{
			if (UGameViewportClient* OldViewport = CurrentViewport.Get())
			{
				OldViewport->RemoveViewportWidgetContent(Old.ToSharedRef());
			}
		}

		constexpr double FadeIn = 0.25, Hold = 1.6, FadeOut = 0.6;
		const double Start = FPlatformTime::Seconds();
		auto Alpha = [Start]()
		{
			const double T = FPlatformTime::Seconds() - Start;
			if (T < FadeIn) return float(T / FadeIn);
			if (T < FadeIn + Hold) return 1.f;
			return float(FMath::Clamp(1.0 - (T - FadeIn - Hold) / FadeOut, 0.0, 1.0));
		};

		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 13);
		TSharedRef<SWidget> Widget = SNew(SBox)
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.f, 18.f, 26.f, 0.f))
			.Visibility(EVisibility::HitTestInvisible)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("Save..")))
				.Font(Font)
				.ShadowOffset(FVector2D(1.f, 1.f))
				.ColorAndOpacity_Lambda([Alpha]() { return FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, Alpha())); })
				.ShadowColorAndOpacity_Lambda([Alpha]() { return FLinearColor(0.f, 0.f, 0.f, 0.8f * Alpha()); })
			];
		Viewport->AddViewportWidgetContent(Widget, 60);
		Current = Widget;
		CurrentViewport = Viewport;

		// remove it once it has faded out
		TWeakPtr<SWidget> WeakWidget = Widget;
		TWeakObjectPtr<UGameViewportClient> WeakViewport = Viewport;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWidget, WeakViewport](float)
		{
			if (TSharedPtr<SWidget> W = WeakWidget.Pin())
			{
				if (UGameViewportClient* V = WeakViewport.Get())
				{
					V->RemoveViewportWidgetContent(W.ToSharedRef());
				}
			}
			return false;
		}), float(FadeIn + Hold + FadeOut + 0.1));
	}

	// Camera occlusion fade: environment materials (trees, rocks, props) dither out the part of themselves that lies
	// inside a capsule from the camera to the player (see Tools/create_camera_occlusion.py). This feeds the capsule
	// end points to the material parameter collection every frame.
	void UpdateCameraOcclusion(UWorld* World, const FVector& CameraPos, const FVector& PlayerPos)
	{
		static TWeakObjectPtr<UMaterialParameterCollection> Collection;
		static bool bTriedLoad = false;   // load once (no per-frame load attempts / log spam if the asset is missing)
		if (!Collection.IsValid() && !bTriedLoad)
		{
			bTriedLoad = true;
			Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Environment/Materials/MPC_CameraOcclusion.MPC_CameraOcclusion"));
		}
		UMaterialParameterCollectionInstance* Instance = (World && Collection.IsValid()) ? World->GetParameterCollectionInstance(Collection.Get()) : nullptr;
		if (Instance)
		{
			Instance->SetVectorParameterValue(TEXT("CameraPos"), FLinearColor(CameraPos.X, CameraPos.Y, CameraPos.Z, 0.f));
			Instance->SetVectorParameterValue(TEXT("PlayerPos"), FLinearColor(PlayerPos.X, PlayerPos.Y, PlayerPos.Z, 0.f));
		}
	}
}

namespace
{
	// turn the character toward the held movement input (relative to the camera); keeps the current facing if nothing is held
	void FaceHeldInputDirection(ACharacter* Character, const FVector2D& MoveInput)
	{
		AController* Controller = Character ? Character->GetController() : nullptr;
		if (!Controller || MoveInput.IsNearlyZero())
		{
			return;
		}

		const FRotationMatrix YawMatrix(FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f));
		FVector Dir = YawMatrix.GetUnitAxis(EAxis::X) * MoveInput.Y + YawMatrix.GetUnitAxis(EAxis::Y) * MoveInput.X;
		Dir.Z = 0.f;
		if (Dir.Normalize())
		{
			Character->SetActorRotation(Dir.Rotation());
		}
	}
}

AOss_TermProjectCharacter::AOss_TermProjectCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	// Free camera: the character turns toward the direction it moves in; rotating the camera doesn't turn the character
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Stick weapon: engine cylinder (100cm tall, 100cm wide, pivot at center) scaled down in code, hidden until equipped
	StickMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StickMesh"));
	StickMesh->SetupAttachment(GetMesh());
	StickMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StickMesh->SetGenerateOverlapEvents(false);
	StickMesh->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		StickMesh->SetStaticMesh(CylinderMesh.Object);
	}
	// the weapon model actually held (BeginPlay puts it on StickMesh; empty = the cylinder above)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WoodSword(TEXT("/Game/Characters/PlayerKnight/Weapon/SM_WoodSword.SM_WoodSword"));
	if (WoodSword.Succeeded())
	{
		WeaponMesh = WoodSword.Object;
	}

	// Lock-on marker: small sphere placed in world space on the target's surface facing the camera
	// lock-on marker: on-screen UMG widget (the old 3D sphere LockOnMarker below stays hidden)
	LockOnWidgetClass = ULockOnWidget::StaticClass();
	static ConstructorHelpers::FClassFinder<ULockOnWidget> LockOnWidgetBP(TEXT("/Game/UI/WBP_LockOn"));
	if (LockOnWidgetBP.Succeeded())
	{
		LockOnWidgetClass = LockOnWidgetBP.Class;
	}

	LockOnMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LockOnMarker"));
	LockOnMarker->SetupAttachment(RootComponent);
	LockOnMarker->SetUsingAbsoluteLocation(true);
	LockOnMarker->SetUsingAbsoluteRotation(true);
	LockOnMarker->SetUsingAbsoluteScale(true);
	LockOnMarker->SetWorldScale3D(FVector(0.08f));
	LockOnMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LockOnMarker->SetGenerateOverlapEvents(false);
	LockOnMarker->SetCastShadow(false);
	LockOnMarker->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		LockOnMarker->SetStaticMesh(SphereMesh.Object);
	}

	// Interaction (E)
	Interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));

	// outdoor / cave ambience, cave reverb
	Ambience = CreateDefaultSubobject<UAmbienceComponent>(TEXT("Ambience"));

	// Health / stamina
	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));

	// Attack hit detection
	MeleeHit = CreateDefaultSubobject<UMeleeHitComponent>(TEXT("MeleeHit"));

	// weapon trail, impact effects, hit stop, camera shake
	CombatFX = CreateDefaultSubobject<UCombatFXComponent>(TEXT("CombatFX"));

	// Potion bottle: engine cylinder scaled down, placed in the right hand on BeginPlay, hidden until drinking
	PotionMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PotionMesh"));
	PotionMesh->SetupAttachment(GetMesh());
	PotionMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PotionMesh->SetGenerateOverlapEvents(false);
	PotionMesh->SetHiddenInGame(true);
	if (CylinderMesh.Succeeded())
	{
		PotionMesh->SetStaticMesh(CylinderMesh.Object);
	}

	// footstep sounds (Export/Sounds/gen_footsteps.py -> Tools/setup_footsteps.py)
	auto LoadSteps = [](const TCHAR* Surface, TArray<TObjectPtr<USoundBase>>& Out)
	{
		for (int32 i = 1; i <= 4; ++i)
		{
			const FString Path = FString::Printf(TEXT("/Game/Audio/Footsteps/%s/SFX_Step_%s_%02d.SFX_Step_%s_%02d"), Surface, Surface, i, Surface, i);
			ConstructorHelpers::FObjectFinder<USoundBase> Sound(*Path);
			if (Sound.Succeeded())
			{
				Out.Add(Sound.Object);
			}
		}
	};
	LoadSteps(TEXT("Grass"), FootstepGrass);
	LoadSteps(TEXT("Dirt"), FootstepDirt);
	LoadSteps(TEXT("Stone"), FootstepStone);
	LoadSteps(TEXT("Snow"), FootstepSnow);
	LoadSteps(TEXT("Leaves"), FootstepLeaves);
	for (int32 i = 1; i <= 3; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Roll/SFX_Roll_%02d.SFX_Roll_%02d"), i, i);
		ConstructorHelpers::FObjectFinder<USoundBase> Sound(*Path);
		if (Sound.Succeeded())
		{
			RollSounds.Add(Sound.Object);
		}
	}

	// Stick combo: slash A (right-high -> left-low), slash B (left-low -> right-high), repeated
	StickComboAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Stick/MM_Stick_Slash_A.MM_Stick_Slash_A"))));
	StickComboAnimations.Add(TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Stick/MM_Stick_Slash_B.MM_Stick_Slash_B"))));
	// when B chains back into A, start A at its wind-up (B already ends with the stick raised)
	// slash A chained after B skips only its first moment (B ends low right, A rises from the ready stance into its wind-up)
	StickComboChainStartTimes = { 0.05f, 0.f };

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AOss_TermProjectCharacter::BeginPlay()
{
	Super::BeginPlay();

	// camera: exact following to start with (the optional attack lag switches it on and off itself).
	// The boom aims along the control rotation anyway; as a child of the capsule it also inherited the character's yaw until
	// its next update, so an instant turn (attack in a new direction, roll) swung the camera around the character for a frame
	CameraBoom->bEnableCameraLag = false;
	CameraBoom->SetUsingAbsoluteRotation(true);

	// apply the (possibly Blueprint-edited) walk speed
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	Stats->OnDeath.AddDynamic(this, &AOss_TermProjectCharacter::HandleDeath);

	// remembered for respawning
	StartTransform = GetActorTransform();
	MeshRelativeTransform = GetMesh()->GetRelativeTransform();
	MeshCollisionProfile = GetMesh()->GetCollisionProfileName();
	CapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();

	// travel target (if it is loaded already; otherwise it registers itself when it streams in)
	if (ABonfire* Main = ABonfire::FindMainBonfire(GetWorld()))
	{
		RegisterMainBonfire(Main);
	}

	// level 1 values (leveling adds on top)
	BaseMaxHealth = Stats->GetMaxHealth();
	BaseMaxStamina = Stats->GetMaxStamina();

	// player options (UI scale, volume)
	GameOptions::ApplyAll(GetWorld());

	// continue from the last bonfire save (stats, position)
	LoadFromSave();

	// title screen once the controller has possessed us
	GetWorldTimerManager().SetTimerForNextTick(this, &AOss_TermProjectCharacter::ShowTitleScreen);

	// potion bottle in the right fist (and the stick grip, shown when equipped)
	PotionCharges = MaxPotionCharges;
	if (WeaponMesh)
	{
		StickMesh->SetStaticMesh(WeaponMesh);
	}
	UpdateHandAttachments();
	if (UMaterialInstanceDynamic* MID = PotionMesh->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), PotionColor);
	}

	// the sword is in the hand from the start (no swap key)
	if (!bStickEquipped)
	{
		DoToggleStick();
	}

	// lock-on marker color
	if (UMaterialInstanceDynamic* MID = LockOnMarker->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.85f, 0.3f));
	}

	// roll speed curve: full speed, then ease out at the end
	RollStrengthCurve = NewObject<UCurveFloat>(this, TEXT("RollStrengthCurve"));
	RollStrengthCurve->FloatCurve.AddKey(0.0f, 1.0f);
	RollStrengthCurve->FloatCurve.AddKey(0.7f, 1.0f);
	RollStrengthCurve->FloatCurve.AddKey(1.0f, 0.2f);

	if (RollAnimation.IsNull() || !KeepLoaded(RollAnimation.LoadSynchronous()))
	{
		UE_LOG(LogOss_TermProject, Warning, TEXT("'%s' Roll animation not found (%s). Rolling will move the character without an animation."), *GetNameSafe(this), *RollAnimation.ToString());
	}

	TArray<TSoftObjectPtr<UAnimSequenceBase>*> AttackAnims = { &LightAttackAnimation, &HeavyAttackAnimation, &StickHeavyAttackAnimation, &StickBlockAnimation, &PotionAnimation };
	for (TSoftObjectPtr<UAnimSequenceBase>& Anim : StickComboAnimations)
	{
		AttackAnims.Add(&Anim);
	}
	for (TSoftObjectPtr<UAnimSequenceBase>* Anim : AttackAnims)
	{
		if (Anim->IsNull() || !KeepLoaded(Anim->LoadSynchronous()))
		{
			UE_LOG(LogOss_TermProject, Warning, TEXT("'%s' Attack animation not found (%s)."), *GetNameSafe(this), *Anim->ToString());
		}
	}

	// the stick attacks step forward through their root bone: make sure root motion extraction is on
	// (same as ticking "Enable Root Motion" on the asset)
	TArray<UAnimSequenceBase*> StickAnims = { StickHeavyAttackAnimation.Get() };
	for (TSoftObjectPtr<UAnimSequenceBase>& Anim : StickComboAnimations)
	{
		StickAnims.Add(Anim.Get());
	}
	for (UAnimSequenceBase* Anim : StickAnims)
	{
		if (UAnimSequence* Sequence = Cast<UAnimSequence>(Anim))
		{
			if (!Sequence->bEnableRootMotion)
			{
				UE_LOG(LogOss_TermProject, Log, TEXT("'%s' Enabling root motion on %s (tick 'Enable Root Motion' on the asset to make this permanent)."), *GetNameSafe(this), *GetNameSafe(Sequence));
				Sequence->bEnableRootMotion = true;
			}
		}
	}

	auto RootDistance = [](const UAnimSequenceBase* Anim) -> float
	{
		return Anim ? Anim->ExtractRootMotionFromRange(0.0, Anim->GetPlayLength(), FAnimExtractContext()).GetTranslation().Size2D() : 0.f;
	};

	// match the stick heavy attack's duration and forward travel to the unarmed charged attack
	StickHeavyPlayRate = 1.f;
	StickHeavyRootMotionScale = 1.f;
	if (bMatchStickHeavyToUnarmed)
	{
		const UAnimSequenceBase* UnarmedHeavy = HeavyAttackAnimation.Get();
		const UAnimSequenceBase* StickHeavy = StickHeavyAttackAnimation.Get();
		if (UnarmedHeavy && StickHeavy && UnarmedHeavy->GetPlayLength() > KINDA_SMALL_NUMBER)
		{
			const float UnarmedDistance = RootDistance(UnarmedHeavy);
			const float StickDistance = RootDistance(StickHeavy);
			StickHeavyPlayRate = StickHeavy->GetPlayLength() / UnarmedHeavy->GetPlayLength();
			StickHeavyRootMotionScale = StickDistance > 1.f ? UnarmedDistance / StickDistance : 1.f;

			UE_LOG(LogOss_TermProject, Log, TEXT("'%s' %s: %.2fs / %.0fcm -> matched to unarmed %.2fs / %.0fcm (play rate %.2f, root motion scale %.2f)"),
				*GetNameSafe(this), *GetNameSafe(StickHeavy), StickHeavy->GetPlayLength(), StickDistance, UnarmedHeavy->GetPlayLength(), UnarmedDistance,
				StickHeavyPlayRate, StickHeavyRootMotionScale);
		}
	}

	// match each slash's duration and forward travel to the unarmed light attack
	StickComboPlayRates.Init(1.f, StickComboAnimations.Num());
	StickComboRootMotionScales.Init(1.f, StickComboAnimations.Num());
	if (bMatchStickAttackToUnarmed)
	{

		const UAnimSequenceBase* Unarmed = LightAttackAnimation.Get();
		const float UnarmedLength = Unarmed ? Unarmed->GetPlayLength() : 0.f;
		const float UnarmedDistance = RootDistance(Unarmed);

		for (int32 i = 0; i < StickComboAnimations.Num(); ++i)
		{
			const UAnimSequenceBase* Slash = StickComboAnimations[i].Get();
			if (!Slash || UnarmedLength <= KINDA_SMALL_NUMBER)
			{
				continue;
			}

			const float SlashDistance = RootDistance(Slash);
			StickComboPlayRates[i] = Slash->GetPlayLength() / UnarmedLength;
			StickComboRootMotionScales[i] = (bMatchStickAttackDistanceToUnarmed && SlashDistance > 1.f) ? UnarmedDistance / SlashDistance : 1.f;

			UE_LOG(LogOss_TermProject, Log, TEXT("'%s' %s: %.2fs / %.0fcm -> matched to unarmed %.2fs / %.0fcm (play rate %.2f, root motion scale %.2f)"),
				*GetNameSafe(this), *GetNameSafe(Slash), Slash->GetPlayLength(), SlashDistance, UnarmedLength, UnarmedDistance,
				StickComboPlayRates[i], StickComboRootMotionScales[i]);
		}
	}
}

void AOss_TermProjectCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Rolling (jumping is disabled; the jump input (Space) rolls instead)
		if (UInputAction* RollInput = RollAction ? RollAction : JumpAction)
		{
			EnhancedInputComponent->BindAction(RollInput, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::DoRoll);
		}

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AOss_TermProjectCharacter::Move);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &AOss_TermProjectCharacter::MoveReleased);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AOss_TermProjectCharacter::MoveReleased);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AOss_TermProjectCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AOss_TermProjectCharacter::Look);

		// Input actions without an asset assigned are created at runtime and mapped in a code-made mapping context
		auto MakeRuntimeAction = [this](const TCHAR* Name, const FKey& Key) -> UInputAction*
		{
			if (!RuntimeInputMappingContext)
			{
				RuntimeInputMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Runtime"));
			}
			UInputAction* Action = NewObject<UInputAction>(this, Name);
			Action->ValueType = EInputActionValueType::Boolean;
			RuntimeInputMappingContext->MapKey(Action, Key);
			return Action;
		};

		if (!SprintAction)
		{
			SprintAction = MakeRuntimeAction(TEXT("IA_Sprint_Runtime"), EKeys::LeftShift);
		}
		if (!AttackAction)
		{
			AttackAction = MakeRuntimeAction(TEXT("IA_Attack_Runtime"), EKeys::LeftMouseButton);
		}
		if (!BlockAction)
		{
			BlockAction = MakeRuntimeAction(TEXT("IA_Block_Runtime"), EKeys::RightMouseButton);
		}
		if (!LockOnAction)
		{
			LockOnAction = MakeRuntimeAction(TEXT("IA_LockOn_Runtime"), EKeys::Q);
		}
		if (!InteractAction)
		{
			InteractAction = MakeRuntimeAction(TEXT("IA_Interact_Runtime"), EKeys::E);
		}
		if (!PotionAction)
		{
			PotionAction = MakeRuntimeAction(TEXT("IA_Potion_Runtime"), EKeys::R);
		}
		// pause menu: Esc (packaged / standalone) and P (Esc stops PIE in the editor)
		PauseAction = MakeRuntimeAction(TEXT("IA_Pause_Runtime"), EKeys::Escape);
		RuntimeInputMappingContext->MapKey(PauseAction, EKeys::P);

		if (RuntimeInputMappingContext)
		{
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
				{
					Subsystem->AddMappingContext(RuntimeInputMappingContext, 0);
				}
			}
		}

		// temporary health / stamina bars for the local player
		if (!StatsOverlay.IsValid())
		{
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
				if (LocalPlayer && LocalPlayer->ViewportClient)
				{
					TWeakObjectPtr<AOss_TermProjectCharacter> WeakThis(this);
					StatsOverlay = PlayerStatsOverlay::Create(Stats, TAttribute<int32>::CreateLambda([WeakThis]()
					{
						return WeakThis.IsValid() ? WeakThis->GetPotionCharges() : 0;
					}), PotionColor, TAttribute<FText>::CreateLambda([WeakThis]()
					{
						return WeakThis.IsValid() ? FText::FromString(FString::Printf(TEXT("Souls  %d"), WeakThis->GetSouls())) : FText::GetEmpty();
					}), TAttribute<FText>::CreateLambda([WeakThis]()
					{
						return WeakThis.IsValid() && WeakThis->Interaction ? WeakThis->Interaction->GetFocusedPrompt() : FText::GetEmpty();
					}), FText::FromString(TEXT("E")), TAttribute<bool>::CreateLambda([WeakThis]()
					{
						// a leech on us: mash E (the HUD shows "!! E !!")
						if (!WeakThis.IsValid() || !WeakThis->GetWorld())
						{
							return false;
						}
						for (TActorIterator<AEnemyLeech> It(WeakThis->GetWorld()); It; ++It)
						{
							if (It->IsAttachedToPlayer(WeakThis.Get()))
							{
								return true;
							}
						}
						return false;
					}));
					LocalPlayer->ViewportClient->AddViewportWidgetContent(StatsOverlay.ToSharedRef(), 10);
					// hand-drawn bars over damaged enemies (under the HUD)
					LocalPlayer->ViewportClient->AddViewportWidgetContent(EnemyHealthBars::Create(GetWorld()), 5);
				}
			}
		}

		// Sprinting
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::DoSprintStart);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AOss_TermProjectCharacter::DoSprintEnd);

		// Attacking
		EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::AttackPressed);

		// Blocking (held)
		EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::DoBlockStart);
		EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Completed, this, &AOss_TermProjectCharacter::DoBlockEnd);
		EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Canceled, this, &AOss_TermProjectCharacter::DoBlockEnd);

		// Lock-on
		EnhancedInputComponent->BindAction(LockOnAction, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::ToggleLockOn);

		// Interacting
		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::DoInteract);

		// Drinking a potion
		EnhancedInputComponent->BindAction(PotionAction, ETriggerEvent::Started, this, &AOss_TermProjectCharacter::DoDrinkPotion);

		// Pause menu
		EnhancedInputComponent->BindActionValueLambda(PauseAction, ETriggerEvent::Started, [this](const FInputActionValue&) { TogglePauseMenu(); });
	}
	else
	{
		UE_LOG(LogOss_TermProject, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AOss_TermProjectCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AOss_TermProjectCharacter::MoveReleased(const FInputActionValue& Value)
{
	CachedMoveInput = FVector2D::ZeroVector;
}

void AOss_TermProjectCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AOss_TermProjectCharacter::DoMove(float Right, float Forward)
{
	// no moving while resting at a bonfire (only E gets up) or in the level-up menu
	if (bIsResting || bInLevelUpMenu)
	{
		return;
	}

	// remember the held direction so a roll can use it
	CachedMoveInput = FVector2D(Right, Forward);

	// no steering while rolling, attacking or blocking
	if (bIsRolling || bIsAttacking || bIsBlocking || bIsStaggered)
	{
		return;
	}

	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AOss_TermProjectCharacter::DoLook(float Yaw, float Pitch)
{
	// the mouse is for the menu
	if (bInLevelUpMenu)
	{
		return;
	}

	// SETTING -> MOUSE SENSITIVITY
	const float Sensitivity = GameOptions::Get().MouseSensitivity;
	Yaw *= Sensitivity;
	Pitch *= Sensitivity;

	// the camera follows the target while locked on; a quick sideways flick switches to the next target on that side
	if (LockOnTarget)
	{
		LockOnSwitchInput += Yaw;
		const float Now = GetWorld()->GetTimeSeconds();
		if (FMath::Abs(LockOnSwitchInput) >= LockOnSwitchThreshold && Now - LastLockOnSwitchTime >= LockOnSwitchCooldown)
		{
			SwitchLockOnTarget(LockOnSwitchInput);
			LockOnSwitchInput = 0.f;
			LastLockOnSwitchTime = Now;
		}
		return;
	}

	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);

		// turning the camera while it lags behind an attack would orbit around an empty point behind the character:
		// UpdateAttackCamera lets it ease back onto the character while the mouse moves
		// (ignores tiny mouse jitter, which used to make the camera rush forward mid-attack)
		if (FMath::Abs(Yaw) + FMath::Abs(Pitch) > 0.3f)
		{
			LastLookInputTime = GetWorld()->GetTimeSeconds();
		}
	}
}

void AOss_TermProjectCharacter::DoJumpStart()
{
	// jumping is disabled; roll instead
	DoRoll();
}

void AOss_TermProjectCharacter::DoJumpEnd()
{
	// jumping is disabled
}

void AOss_TermProjectCharacter::DoRoll()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bIsResting || bInLevelUpMenu || bIsRolling || bIsAttacking || bIsBlocking || bIsStaggered || bIsDrinking || !Movement->IsMovingOnGround() || !Stats->ConsumeStamina(RollStaminaCost))
	{
		return;
	}

	// roll direction: held input relative to the camera, or the facing direction if no input is held
	FVector RollDir = GetActorForwardVector();
	if (!CachedMoveInput.IsNearlyZero() && GetController())
	{
		const FRotator YawRotation(0.f, GetController()->GetControlRotation().Yaw, 0.f);
		const FRotationMatrix YawMatrix(YawRotation);
		RollDir = YawMatrix.GetUnitAxis(EAxis::X) * CachedMoveInput.Y + YawMatrix.GetUnitAxis(EAxis::Y) * CachedMoveInput.X;
	}
	RollDir.Z = 0.f;
	if (!RollDir.Normalize())
	{
		RollDir = GetActorForwardVector();
	}

	bIsRolling = true;
	RollStartTime = GetWorld()->GetTimeSeconds();

	// face the roll direction instantly and don't turn until the roll ends
	SetActorRotation(RollDir.Rotation());
	UpdateRotationMode();

	// play the roll animation on the anim blueprint's slot
	float RollDuration = FallbackRollDuration;
	const float BlendOut = 0.15f;
	if (UAnimSequenceBase* Anim = RollAnimation.Get())
	{
		if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			if (AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, RollSlotName, 0.1f, BlendOut))
			{
				RollDuration = Anim->GetPlayLength();
			}
		}
	}

	// body / cloth / armour sound, follows the character (the anim's contact notifies add the surface)
	if (RollSounds.Num() > 0)
	{
		if (USoundBase* Sound = RollSounds[FMath::RandRange(0, RollSounds.Num() - 1)])
		{
			UGameplayStatics::SpawnSoundAttached(Sound, GetRootComponent(), NAME_None, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, true, RollSoundVolume, 1.f + FMath::FRandRange(-0.04f, 0.04f));
		}
	}

	// push the character along the roll direction
	TSharedPtr<FRootMotionSource_ConstantForce> Force = MakeShared<FRootMotionSource_ConstantForce>();
	Force->InstanceName = TEXT("Roll");
	Force->AccumulateMode = ERootMotionAccumulateMode::Override;
	Force->Priority = 500;
	Force->Force = RollDir * RollSpeed;
	Force->Duration = RollDuration * RollMoveFraction;
	Force->StrengthOverTime = RollStrengthCurve;
	Force->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate); // keep gravity
	Force->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Force->FinishVelocityParams.ClampVelocity = WalkSpeed * 0.5f;
	RollRootMotionID = Movement->ApplyRootMotionSource(Force);

	GetWorldTimerManager().SetTimer(RollEndTimer, this, &AOss_TermProjectCharacter::EndRoll, FMath::Max(RollDuration - BlendOut, 0.1f), false);
}

void AOss_TermProjectCharacter::EndRoll()
{
	bIsRolling = false;
	UpdateRotationMode();
}

void AOss_TermProjectCharacter::AttackPressed(const FInputActionValue& Value)
{
	if (bIsResting || bInLevelUpMenu)
	{
		return;
	}

	// Shift (sprint key) held -> heavy attack
	if (bIsSprinting)
	{
		DoHeavyAttack();
	}
	else
	{
		DoLightAttack();
	}
}

void AOss_TermProjectCharacter::DoLightAttack()
{
	// holding the stick: slash combo instead of the punch
	if (bStickEquipped && StickComboAnimations.Num() > 0)
	{
		StickAttack();
		return;
	}

	PlayAttack(LightAttackAnimation, LightAttackStaminaCost, UnarmedLightDamage, UnarmedLightHitWindow, false);
}

void AOss_TermProjectCharacter::StickAttack()
{
	if (bIsRolling || bIsBlocking || bIsStaggered || bIsDrinking || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	if (bIsAttacking)
	{
		// buffer the next slash once the current one is far enough along (in animation time)
		if (bIsStickAttack && (Now - StickAttackStartTime) * CurrentStickPlayRate >= CurrentStickAttackLength * StickComboInputOpenFraction)
		{
			bStickComboQueued = true;
		}
		return;
	}

	// clicked again shortly after the last slash: continue the combo, otherwise start over
	const bool bContinue = (Now - LastStickAttackEndTime) <= StickComboResetTime;
	PlayStickSlash(bContinue ? NextStickComboIndex : 0, bContinue);
}

bool AOss_TermProjectCharacter::PlayStickSlash(int32 ComboIndex, bool bChained)
{
	if (!StickComboAnimations.IsValidIndex(ComboIndex))
	{
		ComboIndex = 0;
	}

	UAnimSequenceBase* Anim = StickComboAnimations.IsValidIndex(ComboIndex) ? StickComboAnimations[ComboIndex].Get() : nullptr;
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !AnimInstance || !Stats->HasStamina())
	{
		return false;
	}

	const float Length = Anim->GetPlayLength();
	const float StartTime = (bChained && StickComboChainStartTimes.IsValidIndex(ComboIndex)) ? FMath::Clamp(StickComboChainStartTimes[ComboIndex], 0.f, Length * 0.5f) : 0.f;
	const float PlayRate = FMath::Max((StickComboPlayRates.IsValidIndex(ComboIndex) ? StickComboPlayRates[ComboIndex] : 1.f) * StickAttackSpeedMultiplier, 0.05f);
	const float BlendOut = 0.2f;

	if (!AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AttackSlotName, 0.1f, BlendOut, PlayRate, 1, -1.f, StartTime))
	{
		return false;
	}

	Stats->ConsumeStamina(LightAttackStaminaCost);
	ScheduleHitWindow(StickSlashHitWindow, Length, StartTime, PlayRate, StickLightDamage, true);

	// same forward travel as the unarmed attack
	SetAnimRootMotionTranslationScale(StickComboRootMotionScales.IsValidIndex(ComboIndex) ? StickComboRootMotionScales[ComboIndex] : 1.f);

	const float Now = GetWorld()->GetTimeSeconds();
	bIsAttacking = true;
	bIsStickAttack = true;
	bStickComboQueued = false;
	CurrentStickPlayRate = PlayRate;
	StickAttackStartTime = Now - StartTime / PlayRate;
	CurrentStickAttackLength = Length;
	NextStickComboIndex = (ComboIndex + 1) % StickComboAnimations.Num();

	// every slash (chained ones too) faces the lock-on target / held movement direction, otherwise keeps the character's facing
	FaceActionDirection();
	UpdateRotationMode();
	BeginAttackCamera();

	// timers in real time (animation time / play rate)
	GetWorldTimerManager().SetTimer(StickComboChainTimer, this, &AOss_TermProjectCharacter::OnStickComboChainPoint, FMath::Max((Length * StickComboChainFraction - StartTime) / PlayRate, 0.05f), false);
	GetWorldTimerManager().SetTimer(AttackEndTimer, this, &AOss_TermProjectCharacter::EndAttack, FMath::Max((Length - StartTime) / PlayRate - BlendOut, 0.1f), false);
	return true;
}

void AOss_TermProjectCharacter::OnStickComboChainPoint()
{
	if (bIsAttacking && bIsStickAttack && bStickComboQueued)
	{
		PlayStickSlash(NextStickComboIndex, true);
	}
}

void AOss_TermProjectCharacter::DoHeavyAttack()
{
	// holding the stick: overhead smash instead of the charged punch
	if (bStickEquipped && !StickHeavyAttackAnimation.IsNull())
	{
		if (PlayAttack(StickHeavyAttackAnimation, HeavyAttackStaminaCost, StickHeavyDamage, StickHeavyHitWindow, true, StickHeavyPlayRate * StickHeavySpeedMultiplier, StickHeavyRootMotionScale))
		{
			// a heavy attack ends the slash combo
			NextStickComboIndex = 0;
			LastStickAttackEndTime = -1000.f;
		}
		return;
	}

	PlayAttack(HeavyAttackAnimation, HeavyAttackStaminaCost, UnarmedHeavyDamage, UnarmedHeavyHitWindow, false);
}

bool AOss_TermProjectCharacter::IsMetalWeapon() const
{
	return WeaponMesh && WeaponMesh->GetName().Contains(TEXT("Iron"));
}

void AOss_TermProjectCharacter::ScheduleHitWindow(FVector2D Window, float AnimLength, float StartTime, float PlayRate, float Damage, bool bStick, bool bHeavy)
{
	CancelHitWindow();

	// sounds: whoosh when the window opens, impact when it lands (heavy = bigger swing, deeper and louder hit)
	if (bStick)
	{
		MeleeHit->SwingSound = bHeavy ? ECombatSound::SwingHeavy : ECombatSound::SwingLight;
		MeleeHit->SwingPitch = IsMetalWeapon() ? 1.08f : 1.f;		// the thin blade whistles a little higher
		MeleeHit->HitSound = IsMetalWeapon() ? ECombatSound::HitIron : ECombatSound::HitWood;
	}
	else
	{
		MeleeHit->SwingSound = bHeavy ? ECombatSound::SwingHeavy : ECombatSound::SwingFist;
		MeleeHit->SwingPitch = bHeavy ? 1.25f : 1.f;					// a charged punch: shorter arm than a weapon
		MeleeHit->HitSound = ECombatSound::HitFist;
	}
	MeleeHit->SwingVolume = CombatSoundVolume * (bHeavy ? 1.1f : 0.9f);
	MeleeHit->HitVolume = CombatSoundVolume * (bHeavy ? 1.2f : 1.f);
	MeleeHit->HitPitch = bHeavy ? 0.86f : 1.f;

	// Strength
	Damage *= GetDamageMultiplier();

	TArray<FMeleeHitShape> Shapes;
	if (bStick)
	{
		// the whole weapon along its local Z: the engine cylinder is 100cm long and scaled to StickLength,
		// a weapon model is real size (origin = centre of its length)
		const float HalfLength = WeaponMesh ? GetWeaponLength() * 0.5f : 50.f;
		FMeleeHitShape Shape;
		Shape.Component = StickMesh;
		Shape.Start = FVector(0.f, 0.f, -HalfLength);
		Shape.End = FVector(0.f, 0.f, HalfLength);
		Shape.Radius = StickHitRadius;
		Shapes.Add(Shape);
	}
	else
	{
		for (const TCHAR* Bone : { TEXT("hand_r"), TEXT("hand_l") })
		{
			FMeleeHitShape Shape;
			Shape.Component = GetMesh();
			Shape.Socket = Bone;
			Shape.Radius = FistHitRadius;
			Shapes.Add(Shape);
		}
	}

	// animation time -> real time
	PlayRate = FMath::Max(PlayRate, 0.05f);
	const float OpenDelay = (Window.X * AnimLength - StartTime) / PlayRate;
	const float CloseDelay = (Window.Y * AnimLength - StartTime) / PlayRate;
	if (CloseDelay <= 0.f)
	{
		return;
	}

	// effects: the weapon trail runs with the window (fists: no trail, impacts still)
	const bool bMetal = bStick && IsMetalWeapon();
	auto Open = [this, Shapes, Damage, bStick, bHeavy, bMetal]()
	{
		MeleeHit->BeginHitWindow(Shapes, Damage);
		const FMeleeHitShape* Blade = bStick && Shapes.Num() > 0 ? &Shapes[0] : nullptr;
		CombatFX->BeginAttack(Blade ? Blade->Component.Get() : nullptr, Blade ? Blade->Start : FVector::ZeroVector, Blade ? Blade->End : FVector::ZeroVector, bMetal, bHeavy);
	};
	if (OpenDelay <= 0.f)
	{
		Open();
	}
	else
	{
		GetWorldTimerManager().SetTimer(HitWindowStartTimer, FTimerDelegate::CreateWeakLambda(this, Open), OpenDelay, false);
	}
	GetWorldTimerManager().SetTimer(HitWindowEndTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { MeleeHit->EndHitWindow(); CombatFX->EndAttack(); }), CloseDelay, false);
}

void AOss_TermProjectCharacter::CancelHitWindow()
{
	GetWorldTimerManager().ClearTimer(HitWindowStartTimer);
	GetWorldTimerManager().ClearTimer(HitWindowEndTimer);
	MeleeHit->EndHitWindow();
	CombatFX->EndAttack();
}

bool AOss_TermProjectCharacter::PlayAttack(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float StaminaCost, float Damage, FVector2D HitWindow, bool bStick, float PlayRate, float RootMotionScale)
{
	PlayRate = FMath::Max(PlayRate, 0.05f);
	if (bIsAttacking || bIsRolling || bIsBlocking || bIsStaggered || bIsDrinking || !GetCharacterMovement()->IsMovingOnGround() || !Stats->HasStamina())
	{
		return false;
	}

	UAnimSequenceBase* Anim = Animation.Get();
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !AnimInstance)
	{
		return false;
	}

	const float BlendOut = 0.2f;
	if (!AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AttackSlotName, 0.1f, BlendOut, PlayRate))
	{
		return false;
	}

	Stats->ConsumeStamina(StaminaCost);
	const bool bHeavy = &Animation == &HeavyAttackAnimation || &Animation == &StickHeavyAttackAnimation;
	ScheduleHitWindow(HitWindow, Anim->GetPlayLength(), 0.f, PlayRate, Damage, bStick, bHeavy);

	bIsAttacking = true;
	bIsStickAttack = false;
	SetAnimRootMotionTranslationScale(RootMotionScale);

	// attack toward the target / held movement direction (or the current facing), then keep that facing until the attack ends
	FaceActionDirection();
	UpdateRotationMode();
	BeginAttackCamera();

	GetWorldTimerManager().SetTimer(AttackEndTimer, this, &AOss_TermProjectCharacter::EndAttack, FMath::Max(Anim->GetPlayLength() / PlayRate - BlendOut, 0.1f), false);
	return true;
}

void AOss_TermProjectCharacter::EndAttack()
{
	// a click buffered after the chain point: continue the combo right away
	if (bIsStickAttack && bStickComboQueued && bStickEquipped && PlayStickSlash(NextStickComboIndex, true))
	{
		return;
	}

	if (bIsStickAttack)
	{
		LastStickAttackEndTime = GetWorld()->GetTimeSeconds();
		SetAnimRootMotionTranslationScale(1.f);
	}

	CancelHitWindow();
	bIsAttacking = false;
	bIsStickAttack = false;
	bStickComboQueued = false;

	// resume normal turning
	UpdateRotationMode();

	EndAttackCamera();
}

void AOss_TermProjectCharacter::BeginAttackCamera()
{
	// the lag starts at the normal follow speed (camera still glued to the character) and eases down in UpdateAttackCamera:
	// switching straight to the slow speed made the camera brake abruptly at every swing
	GetWorldTimerManager().ClearTimer(CameraCatchUpTimer);
	if (!bAttackCameraLag)
	{
		return;
	}
	if (!CameraBoom->bEnableCameraLag)
	{
		CameraBoom->bEnableCameraLag = true;
		CameraBoom->CameraLagSpeed = CameraFollowSpeed;
	}
	CameraBoom->CameraLagMaxDistance = AttackCameraMaxLag;
}

void AOss_TermProjectCharacter::EndAttackCamera()
{
	// nothing to do: UpdateAttackCamera eases the speed back up once bIsAttacking is false, then switches the lag off
}

void AOss_TermProjectCharacter::ResetAttackCamera()
{
	if (!bIsAttacking)
	{
		CameraBoom->bEnableCameraLag = false;
	}
}

void AOss_TermProjectCharacter::UpdateAttackCamera(float DeltaSeconds)
{
	if (!CameraBoom->bEnableCameraLag)
	{
		return;
	}

	// slow follow while swinging (unless the mouse is turning the camera), normal follow otherwise.
	// The speed changes geometrically (same feel at 1.5 and at 30), so the camera never jumps from braking to rushing
	const bool bLooking = GetWorld()->GetTimeSeconds() - LastLookInputTime < 0.25f;
	const bool bHold = bIsAttacking && !bLooking;
	const float Slow = FMath::Clamp(AttackCameraLagSpeed, 0.1f, CameraFollowSpeed);
	const float Target = bHold ? Slow : CameraFollowSpeed;
	const float Range = FMath::Loge(CameraFollowSpeed / Slow);	// log distance between the two speeds
	const float Time = bHold ? AttackCameraEaseInTime : (bIsAttacking ? 0.15f : AttackCameraCatchUpTime);
	const float Step = Range / FMath::Max(Time, 0.01f) * DeltaSeconds;

	float LogSpeed = FMath::Loge(FMath::Max(CameraBoom->CameraLagSpeed, 0.1f));
	LogSpeed = FMath::FInterpConstantTo(LogSpeed, FMath::Loge(Target), 1.f, Step);
	CameraBoom->CameraLagSpeed = FMath::Exp(LogSpeed);

	// back at the normal follow speed after the attacks: the camera sits on the character, so turning the lag off doesn't snap
	if (!bIsAttacking && CameraBoom->CameraLagSpeed >= CameraFollowSpeed * 0.99f)
	{
		CameraBoom->bEnableCameraLag = false;
	}
}

void AOss_TermProjectCharacter::DoToggleStick()
{
	// no weapon swaps while drinking, staggered or resting
	if (bIsDrinking || bIsStaggered || bIsResting || bInLevelUpMenu)
	{
		return;
	}

	if (bStickEquipped)
	{
		StopBlocking();
		bStickEquipped = false;
		StickMesh->SetHiddenInGame(true);
		return;
	}

	USkeletalMesh* SkelMesh = GetMesh()->GetSkeletalMeshAsset();
	if (!SkelMesh || GetMesh()->GetBoneIndex(StickBoneName) == INDEX_NONE)
	{
		UE_LOG(LogOss_TermProject, Warning, TEXT("'%s' Can't equip stick: bone '%s' not found."), *GetNameSafe(this), *StickBoneName.ToString());
		return;
	}

	// grip from the reference pose (also redone when the body mesh changes)
	UpdateHandAttachments();

	// wood-ish color on the engine's basic shape material (a weapon model has its own material)
	if (!WeaponMesh)
	{
		if (UMaterialInstanceDynamic* MID = StickMesh->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), StickColor);
		}
	}

	StickMesh->SetHiddenInGame(false);
	bStickEquipped = true;
}

float AOss_TermProjectCharacter::GetWeaponLength() const
{
	return WeaponMesh ? WeaponMesh->GetBounds().BoxExtent.Z * 2.f : StickLength;
}

void AOss_TermProjectCharacter::UpdateHandAttachments()
{
	USkeletalMesh* SkelMesh = GetMesh()->GetSkeletalMeshAsset();
	if (!SkelMesh)
	{
		return;
	}

	// grips are worked out in the reference pose, so the result doesn't depend on the current animation
	const FReferenceSkeleton& RefSkel = SkelMesh->GetRefSkeleton();
	auto RefComponentSpace = [&RefSkel](FName Bone) -> FTransform
	{
		FTransform Result = FTransform::Identity;
		for (int32 Index = RefSkel.FindBoneIndex(Bone); Index != INDEX_NONE; Index = RefSkel.GetParentIndex(Index))
		{
			Result = Result * RefSkel.GetRefBonePose()[Index];
		}
		return Result;
	};
	if (RefSkel.FindBoneIndex(TEXT("index_01_r")) == INDEX_NONE || RefSkel.FindBoneIndex(TEXT("pinky_01_r")) == INDEX_NONE
		|| RefSkel.FindBoneIndex(TEXT("middle_01_r")) == INDEX_NONE)
	{
		return;
	}
	const FVector Index = RefComponentSpace(TEXT("index_01_r")).GetLocation();
	const FVector Middle = RefComponentSpace(TEXT("middle_01_r")).GetLocation();
	const FVector Pinky = RefComponentSpace(TEXT("pinky_01_r")).GetLocation();
	const FVector Axis = (Index - Pinky).GetSafeNormal();

	// stick / weapon: runs across the palm along the knuckle line (pinky -> index), gripped near its bottom end
	if (RefSkel.FindBoneIndex(StickBoneName) != INDEX_NONE)
	{
		const FTransform Hand = RefComponentSpace(StickBoneName);
		const FVector Grip = FMath::Lerp(Hand.GetLocation(), Middle, 0.6f);
		const float Length = GetWeaponLength();
		const FVector Center = Grip + Axis * (Length * 0.5f - StickGripFromEnd);

		// the edge (weapon X) faces where the knuckles point from the wrist, like a sword held in a fist
		FVector Edge = Middle - Hand.GetLocation();
		Edge = (Edge - Axis * FVector::DotProduct(Edge, Axis)).GetSafeNormal();
		FQuat Rotation = Edge.IsNearlyZero() ? FRotationMatrix::MakeFromZ(Axis).ToQuat() : FRotationMatrix::MakeFromZX(Axis, Edge).ToQuat();
		Rotation = Rotation * FQuat(FVector::UpVector, FMath::DegreesToRadians(WeaponRoll));

		// engine cylinder is 100 x 100 x 100 with its length along Z; a weapon model is real size
		const FVector Scale = WeaponMesh ? FVector::OneVector : FVector(StickDiameter / 100.f, StickDiameter / 100.f, StickLength / 100.f);
		const FTransform StickComponentSpace(Rotation, Center, Scale);
		StickMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, StickBoneName);
		StickMesh->SetRelativeTransform(StickComponentSpace.GetRelativeTransform(Hand));
	}

	// potion bottle in the right fist: upright along the knuckle line, 6cm wide, 14cm tall, 5cm more on the thumb side
	if (RefSkel.FindBoneIndex(TEXT("hand_r")) != INDEX_NONE)
	{
		const FTransform Hand = RefComponentSpace(TEXT("hand_r"));
		const FVector Grip = FMath::Lerp(Hand.GetLocation(), Middle, 0.6f);
		const FTransform Bottle(FRotationMatrix::MakeFromZ(Axis).ToQuat(), Grip + Axis * 5.f, FVector(0.06f, 0.06f, 0.14f));
		PotionMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r"));
		PotionMesh->SetRelativeTransform(Bottle.GetRelativeTransform(Hand));
	}
}

void AOss_TermProjectCharacter::ChangeBodyMesh(USkeletalMesh* NewMesh, bool bWithSmoke, UStaticMesh* NewWeapon)
{
	const bool bNewBody = NewMesh && NewMesh != GetMesh()->GetSkeletalMeshAsset() && NewMesh != PendingBodyMesh;
	const bool bNewWeapon = NewWeapon && NewWeapon != WeaponMesh && NewWeapon != PendingWeaponMesh;
	if (!bNewBody && !bNewWeapon)
	{
		return;
	}
	if (bNewBody && GetMesh()->GetSkeletalMeshAsset() && NewMesh->GetSkeleton() != GetMesh()->GetSkeletalMeshAsset()->GetSkeleton())
	{
		UE_LOG(LogOss_TermProject, Warning, TEXT("'%s' Body mesh '%s' uses another skeleton (%s): the player animations would not play on it."),
			*GetNameSafe(this), *GetNameSafe(NewMesh), *GetNameSafe(NewMesh->GetSkeleton()));
		return;
	}

	if (bNewBody)
	{
		PendingBodyMesh = NewMesh;
	}
	if (bNewWeapon)
	{
		PendingWeaponMesh = NewWeapon;
	}
	if (bWithSmoke && BodySwapDelay > 0.f)
	{
		// the smoke covers the body first, the new body appears inside it
		ADeathSmoke::Burst(this);
		GetWorldTimerManager().SetTimer(BodySwapTimer, this, &AOss_TermProjectCharacter::ApplyPendingBodyMesh, BodySwapDelay, false);
	}
	else
	{
		if (bWithSmoke)
		{
			ADeathSmoke::Burst(this);
		}
		ApplyPendingBodyMesh();
	}
}

const TArray<TObjectPtr<USoundBase>>& AOss_TermProjectCharacter::GetFootstepSet(EPhysicalSurface Surface) const
{
	switch (Surface)
	{
	case SurfaceType1: return FootstepGrass;
	case SurfaceType2: return FootstepDirt;
	case SurfaceType3: return FootstepStone;
	case SurfaceType4: return FootstepSnow;
	case SurfaceType5: return FootstepLeaves;
	case SurfaceType6:                                   // sand: same as dirt
	case SurfaceType7: return FootstepDirt;              // shallow water: dirt until it has its own sounds
	default: return FootstepStone;                       // meshes without a physical material (rocks, tunnel, bridges)
	}
}

void AOss_TermProjectCharacter::PlayCharacterFootstep(ACharacter* Who, FName FootBone, float Volume, float Pitch)
{
	UWorld* World = Who ? Who->GetWorld() : nullptr;
	if (!World || !Who->GetMesh())
	{
		return;
	}
	const FVector Foot = Who->GetMesh()->GetBoneIndex(FootBone) != INDEX_NONE ? Who->GetMesh()->GetBoneLocation(FootBone)
		: Who->GetActorLocation() - FVector(0.f, 0.f, Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyFootstep), false, Who);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Foot + FVector(0.f, 0.f, 40.f), Foot - FVector(0.f, 0.f, 60.f), ECC_Visibility, Params))
	{
		return;
	}
	const UPhysicalMaterial* PhysMat = Hit.PhysMaterial.Get();
	// the sound sets live on the player class (loaded in its constructor)
	const TArray<TObjectPtr<USoundBase>>& Set = GetDefault<AOss_TermProjectCharacter>()->GetFootstepSet(PhysMat ? PhysMat->SurfaceType.GetValue() : SurfaceType_Default);
	if (Set.Num() == 0)
	{
		return;
	}
	USoundBase* Sound = Set[FMath::RandRange(0, Set.Num() - 1)];
	UGameplayStatics::PlaySoundAtLocation(Who, Sound, Hit.ImpactPoint, Volume, Pitch * FMath::FRandRange(0.95f, 1.05f), 0.f,
		UCombatAudioSubsystem::GetAttenuation(Who));
}

void AOss_TermProjectCharacter::Landed(const FHitResult& Hit)
{
	// fall speed before the landing zeroes it
	const float FallSpeed = -GetVelocity().Z;
	Super::Landed(Hit);

	if (FallSpeed < LandingMinSpeed || Stats->IsDead())
	{
		return;
	}
	const float Alpha = FMath::GetMappedRangeValueClamped(FVector2D(LandingMinSpeed, LandingHeavySpeed), FVector2D(0.f, 1.f), FallSpeed);
	const float Volume = FMath::Lerp(1.2f, 2.2f, Alpha);
	PlayFootstep(TEXT("foot_l"), Volume, false, true);
	PlayFootstep(TEXT("foot_r"), Volume * 0.85f, false, true);
	if (FallSpeed >= LandingHeavySpeed)
	{
		// big drop: the whole body (and armour) comes down
		UCombatAudioSubsystem::Play(this, ECombatSound::HeavyStep, GetActorLocation() - FVector(0.f, 0.f, 80.f), 0.6f, 1.35f);
	}
}

void AOss_TermProjectCharacter::PlayFootstep(FName FootBone, float VolumeScale, bool bRollContact, bool bLanding)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// (Landed() runs while the movement mode is still Falling)
	if (!Move || (!Move->IsMovingOnGround() && !bLanding) || Stats->IsDead() || (bIsRolling && !bRollContact))
	{
		return;
	}

	// under the foot (fall back to the capsule bottom if the bone is missing)
	const FVector Foot = GetMesh()->GetBoneIndex(FootBone) != INDEX_NONE ? GetMesh()->GetBoneLocation(FootBone)
		: GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Footstep), false, this);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Foot + FVector(0.f, 0.f, 40.f), Foot - FVector(0.f, 0.f, 60.f), ECC_Visibility, Params))
	{
		return;
	}

	const UPhysicalMaterial* PhysMat = Hit.PhysMaterial.Get();
	const EPhysicalSurface Surface = PhysMat ? PhysMat->SurfaceType.GetValue() : SurfaceType_Default;

	// dust from the ground: roll contacts, landings, running steps
	{
		FVector MoveDir = GetVelocity().GetSafeNormal2D();
		if (MoveDir.IsNearlyZero())
		{
			MoveDir = GetActorForwardVector();
		}
		if (bRollContact)
		{
			AHitEffect::SpawnSurfaceDust(this, Hit.ImpactPoint, Hit.ImpactNormal, uint8(Surface), EDustKind::Roll, MoveDir);
		}
		else if (bLanding)
		{
			AHitEffect::SpawnSurfaceDust(this, Hit.ImpactPoint, Hit.ImpactNormal, uint8(Surface), EDustKind::Land, MoveDir, VolumeScale / 1.2f);
		}
		else if (GetVelocity().Size2D() > RunDustMinSpeed)
		{
			AHitEffect::SpawnSurfaceDust(this, Hit.ImpactPoint, Hit.ImpactNormal, uint8(Surface), EDustKind::Step, MoveDir);
		}
	}

	const TArray<TObjectPtr<USoundBase>>* Set = &GetFootstepSet(Surface);
	if (Set->Num() == 0)
	{
		return;
	}

	// random variant, never the same one twice in a row
	int32 Index = FMath::RandRange(0, Set->Num() - 1);
	if (Set->Num() > 1 && (*Set)[Index] == LastFootstepSound)
	{
		Index = (Index + 1 + FMath::RandRange(0, Set->Num() - 2)) % Set->Num();
	}
	USoundBase* Sound = (*Set)[Index];
	LastFootstepSound = Sound;

	// louder when running
	const float Speed = GetVelocity().Size2D();
	const float Alpha = FMath::GetMappedRangeValueClamped(FVector2D(150.f, 600.f), FVector2D(0.f, 1.f), Speed);
	// x0.7: player footsteps were too loud (user, 2026-12-06)
	const float Volume = FMath::Lerp(FootstepVolumeWalk, FootstepVolumeRun, Alpha) * VolumeScale * 0.7f;
	const float Pitch = 1.f + FMath::FRandRange(-FootstepPitchJitter, FootstepPitchJitter);
	// shared 3D falloff: gives the step a reverb send (cave reverb)
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Hit.ImpactPoint, Volume, Pitch, 0.f, UCombatAudioSubsystem::GetAttenuation(this));

	if (CVarFootstepDebug.GetValueOnGameThread())
	{
		UE_LOG(LogOss_TermProject, Display, TEXT("Step %s: %s (%s) on %s"),
			*FootBone.ToString(), *GetNameSafe(PhysMat), *GetNameSafe(Sound), *GetNameSafe(Hit.GetActor()));
	}
}

void AOss_TermProjectCharacter::ApplyPendingBodyMesh()
{
	USkeletalMesh* NewMesh = PendingBodyMesh;
	UStaticMesh* NewWeapon = PendingWeaponMesh;
	PendingBodyMesh = nullptr;
	PendingWeaponMesh = nullptr;
	if (!NewMesh && !NewWeapon)
	{
		return;
	}
	if (NewMesh)
	{
		// keeps the anim instance and the current pose (same skeleton); the new mesh's own materials + physics asset
		GetMesh()->EmptyOverrideMaterials();
		GetMesh()->SetSkeletalMeshAsset(NewMesh);
		UE_LOG(LogOss_TermProject, Log, TEXT("'%s' body mesh -> %s"), *GetNameSafe(this), *GetNameSafe(NewMesh));
	}
	if (NewWeapon)
	{
		// same proportions as the old weapon (grip, length) -> same anims; the grip below follows its length anyway
		WeaponMesh = NewWeapon;
		StickMesh->EmptyOverrideMaterials();
		StickMesh->SetStaticMesh(NewWeapon);
		UE_LOG(LogOss_TermProject, Log, TEXT("'%s' weapon -> %s"), *GetNameSafe(this), *GetNameSafe(NewWeapon));
	}
	UpdateHandAttachments();
}

void AOss_TermProjectCharacter::DoInteract()
{
	// the new-game controls guide: E closes it and does nothing else
	if (CloseControlsGuide())
	{
		return;
	}

	// a leech stuck to the body: E tugs at it (works even mid-attack / staggered), nothing else happens
	if (!Stats->IsDead() && AEnemyLeech::TryShakeOff(this))
	{
		return;
	}

	// E again at the bonfire: stand up (not while fading to the main bonfire)
	if (bTravelling)
	{
		return;
	}
	// E in the level-up menu: close it (checked first: the menu can be open while resting at the main bonfire)
	if (bInLevelUpMenu)
	{
		CloseLevelUpMenu();
		return;
	}
	if (bIsResting)
	{
		StopResting();
		return;
	}

	if (IsBusy() || bIsDrinking || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}

	Interaction->TryInteract();
}

void AOss_TermProjectCharacter::DoDrinkPotion()
{
	if (bIsDrinking || IsBusy() || PotionCharges <= 0 || Stats->IsDead() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}

	// upper-body animation: the legs keep walking (needs the PotionSlotName slot behind a Layered blend per bone in the anim blueprint)
	float Duration = FallbackPotionDuration;
	const float BlendOut = 0.2f;
	UAnimSequenceBase* Anim = PotionAnimation.Get();
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && AnimInstance && AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, PotionSlotName, 0.15f, BlendOut))
	{
		Duration = Anim->GetPlayLength();
	}

	--PotionCharges;
	bIsDrinking = true;

	// weapon away, bottle in hand
	StickMesh->SetHiddenInGame(true);
	PotionMesh->SetHiddenInGame(false);
	UpdateRotationMode();
	UCombatAudioSubsystem::PlayAttached(PotionMesh, ECombatSound::PotionSlosh, 0.9f);

	GetWorldTimerManager().SetTimer(PotionHealTimer, this, &AOss_TermProjectCharacter::ApplyPotionHeal, FMath::Max(Duration * PotionHealFraction, 0.05f), false);
	GetWorldTimerManager().SetTimer(PotionEndTimer, this, &AOss_TermProjectCharacter::EndDrinkPotion, FMath::Max(Duration - BlendOut, 0.1f), false);
}

void AOss_TermProjectCharacter::ApplyPotionHeal()
{
	Stats->Heal(Stats->GetMaxHealth() * PotionHealPercent);
	AHitEffect::SpawnHeal(this, this);
}

void AOss_TermProjectCharacter::EndDrinkPotion()
{
	bIsDrinking = false;
	PotionMesh->SetHiddenInGame(true);
	StickMesh->SetHiddenInGame(!bStickEquipped);
	UpdateRotationMode();
}

void AOss_TermProjectCharacter::DoBlockStart()
{
	bBlockHeld = true;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bStickEquipped || bIsResting || bInLevelUpMenu || bIsBlocking || bIsRolling || bIsAttacking || bIsStaggered || bIsDrinking || !Movement->IsMovingOnGround())
	{
		return;
	}

	UAnimSequenceBase* Anim = StickBlockAnimation.Get();
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !AnimInstance)
	{
		return;
	}

	// the animation is a held pose: the blend-in raises the stick, looping keeps it up while the button is held
	if (!AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AttackSlotName, BlockRaiseTime, BlockLowerTime, 1.f, 100000))
	{
		return;
	}

	bIsBlocking = true;
	BlockStartTime = GetWorld()->GetTimeSeconds();

	// block toward the target / held movement direction (or the current facing) and stand still while blocking
	FaceActionDirection();
	UpdateRotationMode();
	Movement->StopMovementImmediately();
}

void AOss_TermProjectCharacter::DoBlockEnd()
{
	bBlockHeld = false;

	// frozen after a block: the guard stays up until the stagger ends
	if (!bIsStaggered)
	{
		StopBlocking();
	}
}

void AOss_TermProjectCharacter::StopBlocking()
{
	if (!bIsBlocking)
	{
		return;
	}

	bIsBlocking = false;

	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->StopSlotAnimation(BlockLowerTime, AttackSlotName);
	}

	UpdateRotationMode();
}

void AOss_TermProjectCharacter::DoSprintStart()
{
	bIsSprinting = true;
	bSprintExhausted = false;
	UpdateRotationMode();
}

void AOss_TermProjectCharacter::DoSprintEnd()
{
	bIsSprinting = false;
	bSprintExhausted = false;
	UpdateRotationMode();
}

bool AOss_TermProjectCharacter::IsSprintActive() const
{
	return bIsSprinting && !bSprintExhausted && !bIsDrinking && Stats->HasStamina();
}

float AOss_TermProjectCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (Damage <= 0.f || Stats->IsDead() || bIsResting)
	{
		return 0.f;
	}

	// rolling through the hit
	if (IsInvincible())
	{
		ShowCombatText(TEXT("DODGE"), FColor::Cyan);
		return 0.f;
	}

	// guarding against a hit from the front
	if (bIsBlocking && IsInFront(DamageCauser))
	{
		// guard sounds come from the weapon held up in front
		const FVector GuardPoint = StickMesh ? StickMesh->GetComponentLocation() : GetActorLocation() + GetActorForwardVector() * 40.f;
		const FVector GuardDir = DamageCauser ? (GuardPoint - DamageCauser->GetActorLocation()).GetSafeNormal() : -GetActorForwardVector();

		// guard raised just before the hit: nothing lost, no stagger
		if (GetWorld()->GetTimeSeconds() - BlockStartTime <= PerfectBlockWindow)
		{
			ShowCombatText(TEXT("PERFECT BLOCK"), FColor::Yellow);
			UCombatAudioSubsystem::Play(this, ECombatSound::PerfectBlock, GuardPoint, CombatSoundVolume);
			CombatFX->Guard(EHitFX::PerfectBlock, GuardPoint, GuardDir);
			return 0.f;
		}

		// normal block: stamina instead of health, then a short freeze. Not enough stamina: the guard breaks
		const float StaminaCost = Damage * BlockStaminaPerDamage;
		const bool bGuardBreak = Stats->GetStamina() < StaminaCost;
		Stats->ConsumeStamina(StaminaCost);

		if (bGuardBreak)
		{
			ShowCombatText(TEXT("GUARD BREAK"), FColor::Red);
			UCombatAudioSubsystem::Play(this, ECombatSound::GuardBreak, GuardPoint, CombatSoundVolume);
			CombatFX->Guard(EHitFX::GuardBreak, GuardPoint, GuardDir);
			bBlockHeld = false;
			StopBlocking();
			StartStagger(GuardBreakStaggerTime);
		}
		else
		{
			ShowCombatText(TEXT("BLOCK"), FColor::White);
			UCombatAudioSubsystem::Play(this, IsMetalWeapon() ? ECombatSound::BlockIron : ECombatSound::BlockWood, GuardPoint, CombatSoundVolume);
			CombatFX->Guard(IsMetalWeapon() ? EHitFX::BlockIron : EHitFX::BlockWood, GuardPoint, GuardDir);
			StartStagger(BlockStaggerTime);
		}
		return 0.f;
	}

	const float Taken = Stats->ApplyDamage(Damage, DamageCauser);
	if (Taken > 0.f)
	{
		// body thud + armour rattle, on the chest (the killing blow too)
		UCombatAudioSubsystem::PlayAttached(GetMesh(), ECombatSound::PlayerHurt, CombatSoundVolume);

		// impact on the chest, on the side the hit came from
		const FVector Chest = GetMesh() && GetMesh()->DoesSocketExist(TEXT("spine_03")) ? GetMesh()->GetSocketLocation(TEXT("spine_03")) : GetActorLocation() + FVector(0.f, 0.f, 40.f);
		FVector From = DamageCauser ? DamageCauser->GetActorLocation() - Chest : GetActorForwardVector();
		From.Z = 0.f;
		From = From.GetSafeNormal();
		if (From.IsNearlyZero())
		{
			From = GetActorForwardVector();
		}
		CombatFX->PlayerHurt(Chest + From * 25.f, -From, Taken / FMath::Max(Stats->GetMaxHealth() * 0.3f, 1.f));
	}
	if (Taken > 0.f && !Stats->IsDead())
	{
		PlayHitReaction(DamageCauser);
	}
	return Taken;
}

void AOss_TermProjectCharacter::CancelAllActions()
{
	FTimerManager& Timers = GetWorldTimerManager();

	// a hit (or death) closes the level-up menu
	CloseLevelUpMenu();

	// roll (and its push)
	Timers.ClearTimer(RollEndTimer);
	if (bIsRolling)
	{
		GetCharacterMovement()->RemoveRootMotionSourceByID(RollRootMotionID);
		bIsRolling = false;
	}

	// attack / combo
	Timers.ClearTimer(AttackEndTimer);
	Timers.ClearTimer(StickComboChainTimer);
	CancelHitWindow();
	if (bIsAttacking)
	{
		bIsAttacking = false;
		bIsStickAttack = false;
		bStickComboQueued = false;
		NextStickComboIndex = 0;
		LastStickAttackEndTime = -1000.f;
		SetAnimRootMotionTranslationScale(1.f);
		EndAttackCamera();
	}

	// guard (the button has to be pressed again)
	StopBlocking();

	// potion: interrupted before the heal = the charge is lost
	Timers.ClearTimer(PotionHealTimer);
	Timers.ClearTimer(PotionEndTimer);
	if (bIsDrinking)
	{
		EndDrinkPotion();
	}

	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->StopAllMontages(0.1f);
	}
}

void AOss_TermProjectCharacter::PlayHitReaction(AActor* DamageCauser)
{
	CancelAllActions();

	// turn toward the attacker (the flinch animation is a hit from the front)
	if (DamageCauser)
	{
		FVector Dir = DamageCauser->GetActorLocation() - GetActorLocation();
		Dir.Z = 0.f;
		if (!Dir.IsNearlyZero())
		{
			SetActorRotation(Dir.Rotation());
		}
	}

	if (UAnimSequenceBase* Anim = KeepLoaded(HitReactAnimation.LoadSynchronous()))
	{
		if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, AttackSlotName, 0.05f, 0.2f);
		}
	}

	StartStagger(HitStaggerTime);
}

bool AOss_TermProjectCharacter::IsInvincible() const
{
	if (!bIsRolling)
	{
		return false;
	}

	const float T = GetWorld()->GetTimeSeconds() - RollStartTime;
	return T >= RollInvincibleStart && T <= RollInvincibleStart + RollInvincibleDuration;
}

bool AOss_TermProjectCharacter::IsInFront(const AActor* DamageCauser) const
{
	if (!DamageCauser)
	{
		return true;
	}

	FVector ToCauser = DamageCauser->GetActorLocation() - GetActorLocation();
	ToCauser.Z = 0.f;
	if (!ToCauser.Normalize())
	{
		return true;
	}

	return FVector::DotProduct(GetActorForwardVector(), ToCauser) >= FMath::Cos(FMath::DegreesToRadians(BlockAngle));
}

void AOss_TermProjectCharacter::StartStagger(float Duration)
{
	bIsStaggered = true;
	GetCharacterMovement()->StopMovementImmediately();
	UpdateRotationMode();
	GetWorldTimerManager().SetTimer(StaggerTimer, this, &AOss_TermProjectCharacter::EndStagger, FMath::Max(Duration, 0.01f), false);
}

void AOss_TermProjectCharacter::EndStagger()
{
	bIsStaggered = false;

	// the block button was released while frozen
	if (bIsBlocking && !bBlockHeld)
	{
		StopBlocking();
	}

	UpdateRotationMode();
}

void AOss_TermProjectCharacter::ShowCombatText(const FString& Text, const FColor& Color) const
{
	UE_LOG(LogOss_TermProject, Log, TEXT("'%s' %s"), *GetNameSafe(this), *Text);
}

void AOss_TermProjectCharacter::HandleDeath(AActor* DamageCauser)
{
	// stop everything
	CloseLevelUpMenu();
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	bIsStaggered = false;
	bBlockHeld = false;
	StopBlocking();
	ClearLockOn();
	GetWorldTimerManager().ClearTimer(RollEndTimer);
	GetWorldTimerManager().ClearTimer(AttackEndTimer);
	GetWorldTimerManager().ClearTimer(StickComboChainTimer);
	CancelHitWindow();
	GetWorldTimerManager().ClearTimer(PotionHealTimer);
	GetWorldTimerManager().ClearTimer(PotionEndTimer);
	bIsRolling = bIsAttacking = bIsSprinting = bIsDrinking = false;
	Interaction->SetInteractionEnabled(false);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}

	// collapse as a ragdoll
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	// gone in a puff of white smoke (shown again in Respawn)
	ADeathSmoke::Poof(this);

	HUDBanner::ShowDeath(this, RespawnDelay);

	// souls stay where we fell; souls still lying there from the previous death are lost
	if (DroppedSouls)
	{
		DroppedSouls->Destroy();
		DroppedSouls = nullptr;
	}
	if (Souls > 0)
	{
		DroppedSouls = ASoulDrop::SpawnAt(this, GetActorLocation(), Souls);
		Souls = 0;
	}

	// back at the last bonfire after a moment
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AOss_TermProjectCharacter::Respawn, FMath::Max(RespawnDelay, 0.1f), false);

	UCombatAudioSubsystem::Play2D(this, ECombatSound::YouDied);

	UE_LOG(LogOss_TermProject, Log, TEXT("'%s' died (killed by %s)"), *GetNameSafe(this), *GetNameSafe(DamageCauser));
}

void AOss_TermProjectCharacter::Respawn()
{
	// move to the bonfire (or where the level started) FIRST, while collision is still off:
	// turning collision back on at the death spot would instantly pick up the souls dropped there
	const FTransform Target = LastBonfire ? LastBonfire->GetRespawnTransform() : StartTransform;
	const FRotator Facing(0.f, Target.Rotator().Yaw, 0.f);
	TeleportTo(Target.GetLocation(), Facing);

	// alive before collision comes back, so souls dropped right next to the respawn spot still count
	Stats->RestoreAll();

	// un-ragdoll: physics off, mesh back under the capsule
	USkeletalMeshComponent* SkelMesh = GetMesh();
	SkelMesh->SetSimulatePhysics(false);
	SkelMesh->SetAllBodiesSimulatePhysics(false);
	SkelMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	SkelMesh->SetRelativeTransform(MeshRelativeTransform);
	SkelMesh->SetCollisionProfileName(MeshCollisionProfile);
	if (UAnimInstance* AnimInstance = SkelMesh->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.f);
	}
	GetCapsuleComponent()->SetCollisionEnabled(CapsuleCollision);
	SetActorHiddenInGame(false);	// hidden by the death smoke

	if (AController* PC = GetController())
	{
		PC->SetControlRotation(Facing);
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Walking);

	// fresh state
	Stats->RestoreAll();
	RefillPotions();
	GetWorldTimerManager().ClearTimer(RestAnimTimer);
	GetWorldTimerManager().ClearTimer(TravelTimer);
	HideTravelMenu();
	bTravelling = false;
	bIsResting = false;
	bIsStandingUp = false;
	bSprintExhausted = false;
	CachedMoveInput = FVector2D::ZeroVector;
	PotionMesh->SetHiddenInGame(true);
	StickMesh->SetHiddenInGame(!bStickEquipped);
	ResetAttackCamera();
	UpdateRotationMode();

	Interaction->SetInteractionEnabled(true);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		EnableInput(PC);
	}

	// the world comes back too
	AEnemyCharacter::ResetAllEnemies(this);

	UE_LOG(LogOss_TermProject, Log, TEXT("'%s' respawned at %s"), *GetNameSafe(this), LastBonfire ? *GetNameSafe(LastBonfire) : TEXT("the start"));
}

void AOss_TermProjectCharacter::AddSouls(int32 Amount, bool bPlaySound)
{
	Souls = FMath::Max(Souls + Amount, 0);
	if (Amount > 0 && bPlaySound)
	{
		UCombatAudioSubsystem::Play2D(this, ECombatSound::SoulGain, 0.8f);
	}
}

int32 AOss_TermProjectCharacter::GetStatLevel(ELevelStat Stat) const
{
	switch (Stat)
	{
	case ELevelStat::Vigor:		return VigorLevel;
	case ELevelStat::Endurance:	return EnduranceLevel;
	case ELevelStat::Strength:	return StrengthLevel;
	default:					return 1;
	}
}

bool AOss_TermProjectCharacter::LevelUp(ELevelStat Stat)
{
	const int32 Cost = GetLevelUpCost();
	if (Souls < Cost || Stats->IsDead())
	{
		return false;
	}

	Souls -= Cost;
	switch (Stat)
	{
	case ELevelStat::Vigor:
		++VigorLevel;
		Stats->SetMaxHealth(BaseMaxHealth + (VigorLevel - 1) * HealthPerVigor);
		break;
	case ELevelStat::Endurance:
		++EnduranceLevel;
		Stats->SetMaxStamina(BaseMaxStamina + (EnduranceLevel - 1) * StaminaPerEndurance);
		break;
	case ELevelStat::Strength:
		++StrengthLevel;
		break;
	}

	UE_LOG(LogOss_TermProject, Log, TEXT("'%s' leveled up to %d (cost %d souls)"), *GetNameSafe(this), GetPlayerLevel(), Cost);
	UCombatAudioSubsystem::Play2D(this, ECombatSound::LevelUp);
	AHitEffect::SpawnLevelUp(this, this);
	return true;
}

void AOss_TermProjectCharacter::OpenLevelUpMenu(AActor* Npc)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (bInLevelUpMenu || Stats->IsDead() || !LocalPlayer || !LocalPlayer->ViewportClient)
	{
		return;
	}

	// stop and face the NPC
	bIsSprinting = false;
	CachedMoveInput = FVector2D::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();
	if (Npc)
	{
		FVector ToNpc = Npc->GetActorLocation() - GetActorLocation();
		ToNpc.Z = 0.f;
		if (!ToNpc.IsNearlyZero())
		{
			SetActorRotation(ToNpc.Rotation());
		}
	}
	bInLevelUpMenu = true;
	UpdateRotationMode();

	LevelUpMenu = LevelUpMenuWidget::Create(this);
	LocalPlayer->ViewportClient->AddViewportWidgetContent(LevelUpMenu.ToSharedRef(), 20);
	UCombatAudioSubsystem::Play2D(this, ECombatSound::MenuOpen);

	// mouse cursor for the buttons; keys still reach the game (E closes)
	PC->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(InputMode);
}

void AOss_TermProjectCharacter::CloseLevelUpMenu()
{
	if (!bInLevelUpMenu)
	{
		return;
	}
	bInLevelUpMenu = false;
	UCombatAudioSubsystem::Play2D(this, ECombatSound::MenuClose);

	if (LevelUpMenu.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(LevelUpMenu.ToSharedRef());
		}
		LevelUpMenu.Reset();
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
	UpdateRotationMode();

	// opened from the main bonfire's rest menu: save the new levels and bring that menu back
	if (bIsResting && !bIsStandingUp && LastBonfire)
	{
		SaveAtBonfire(LastBonfire);
		ShowTravelMenu();
	}
}

void AOss_TermProjectCharacter::StartResting(ABonfire* Bonfire)
{
	if (bIsResting || Stats->IsDead() || !Bonfire)
	{
		return;
	}

	// drop whatever was going on
	StopBlocking();
	ClearLockOn();
	bIsSprinting = false;
	CachedMoveInput = FVector2D::ZeroVector;
	GetCharacterMovement()->StopMovementImmediately();

	bIsResting = true;
	bIsStandingUp = false;
	LastBonfire = Bonfire;

	// face the fire
	FVector ToFire = Bonfire->GetActorLocation() - GetActorLocation();
	ToFire.Z = 0.f;
	if (!ToFire.IsNearlyZero())
	{
		SetActorRotation(ToFire.Rotation());
	}
	UpdateRotationMode();

	// weapon away, kneel down, then hold the kneeling pose
	StickMesh->SetHiddenInGame(true);
	PotionMesh->SetHiddenInGame(true);
	const float DownLength = PlayRestAnimation(RestDownAnimation, 0.2f, 0.f);
	if (DownLength > 0.f)
	{
		GetWorldTimerManager().SetTimer(RestAnimTimer, this, &AOss_TermProjectCharacter::PlayRestIdle, FMath::Max(DownLength - 0.05f, 0.05f), false);
	}
	else
	{
		PlayRestIdle();
	}

	// soulslike rest: full health, stamina and potions, and the enemies come back
	Stats->RestoreAll();
	RefillPotions();
	AEnemyCharacter::ResetAllEnemies(this);

	if (Bonfire->IsMainBonfire())
	{
		RegisterMainBonfire(Bonfire);
	}

	// the only place the game is saved
	SaveAtBonfire(Bonfire);

	// travel (other bonfires) and/or level up (main bonfire after the 3 bosses); shows nothing if neither applies
	ShowTravelMenu();
}

void AOss_TermProjectCharacter::SaveAtBonfire(ABonfire* Bonfire)
{
	USoulsSaveGame* Save = Cast<USoulsSaveGame>(UGameplayStatics::CreateSaveGameObject(USoulsSaveGame::StaticClass()));
	if (!Save || !Bonfire)
	{
		return;
	}
	Save->Souls = Souls;
	Save->VigorLevel = VigorLevel;
	Save->EnduranceLevel = EnduranceLevel;
	Save->StrengthLevel = StrengthLevel;
	Save->BonfireName = Bonfire->GetFName();
	Save->BonfireRespawn = Bonfire->GetRespawnTransform();
	if (const UBossProgressSubsystem* Progress = GetWorld()->GetSubsystem<UBossProgressSubsystem>())
	{
		Save->DefeatedBosses = Progress->GetDefeatedBosses();
	}
	Save->bKnowsMainBonfire = bKnowsMainBonfire;
	Save->MainBonfireRespawn = MainBonfireRespawn;
	// the body the player has now (a swap still in its smoke counts already)
	USkeletalMesh* Body = PendingBodyMesh ? PendingBodyMesh.Get() : GetMesh()->GetSkeletalMeshAsset();
	Save->BodyMesh = FSoftObjectPath(Body);
	UStaticMesh* Weapon = PendingWeaponMesh ? PendingWeaponMesh.Get() : WeaponMesh.Get();
	Save->WeaponMesh = FSoftObjectPath(Weapon);

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, USoulsSaveGame::SlotName, USoulsSaveGame::UserIndex);
	UE_LOG(LogOss_TermProject, Log, TEXT("Save at '%s': %s"), *GetNameSafe(Bonfire), bSaved ? TEXT("ok") : TEXT("FAILED"));
	if (bSaved)
	{
		ShowSaveIndicator(GetWorld());
	}
}

void AOss_TermProjectCharacter::LoadFromSave()
{
	const USoulsSaveGame* Save = USoulsSaveGame::Load();
	if (!Save)
	{
		return;
	}

	Souls = Save->Souls;
	VigorLevel = FMath::Max(Save->VigorLevel, 1);
	EnduranceLevel = FMath::Max(Save->EnduranceLevel, 1);
	StrengthLevel = FMath::Max(Save->StrengthLevel, 1);
	Stats->SetMaxHealth(BaseMaxHealth + (VigorLevel - 1) * HealthPerVigor);
	Stats->SetMaxStamina(BaseMaxStamina + (EnduranceLevel - 1) * StaminaPerEndurance);
	Stats->RestoreAll();

	if (Save->bKnowsMainBonfire && !bKnowsMainBonfire)
	{
		MainBonfireRespawn = Save->MainBonfireRespawn;
		bKnowsMainBonfire = true;
	}

	// body mesh + weapon changed by a model swap volume (no smoke on load)
	{
		USkeletalMesh* Body = Save->BodyMesh.IsValid() ? Cast<USkeletalMesh>(Save->BodyMesh.TryLoad()) : nullptr;
		UStaticMesh* Weapon = Save->WeaponMesh.IsValid() ? Cast<UStaticMesh>(Save->WeaponMesh.TryLoad()) : nullptr;
		ChangeBodyMesh(Body, false, Weapon);
	}

	// wake up in front of the saved bonfire
	if (!Save->BonfireName.IsNone())
	{
		const FRotator Facing(0.f, Save->BonfireRespawn.Rotator().Yaw, 0.f);
		TeleportTo(Save->BonfireRespawn.GetLocation(), Facing);
		if (AController* C = GetController())
		{
			C->SetControlRotation(Facing);
		}
		// World Partition may not have streamed the ground in yet: hold still until the bonfire there has loaded
		GetCharacterMovement()->DisableMovement();
		PendingBonfireName = Save->BonfireName;
		PendingBonfireTries = 0;
		AdoptSavedBonfire();
	}
	UE_LOG(LogOss_TermProject, Log, TEXT("Loaded save: level %d, %d souls, bonfire %s"), GetPlayerLevel(), Souls, *Save->BonfireName.ToString());
}

void AOss_TermProjectCharacter::AdoptSavedBonfire()
{
	for (TActorIterator<ABonfire> It(GetWorld()); It; ++It)
	{
		if (It->GetFName() == PendingBonfireName)
		{
			LastBonfire = *It;
			PendingBonfireName = NAME_None;
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			return;
		}
	}
	// still streaming in around the player (up to ~10 s, then let go anyway)
	if (++PendingBonfireTries < 50)
	{
		GetWorldTimerManager().SetTimer(PendingBonfireTimer, this, &AOss_TermProjectCharacter::AdoptSavedBonfire, 0.2f, false);
	}
	else
	{
		UE_LOG(LogOss_TermProject, Warning, TEXT("Saved bonfire '%s' not found"), *PendingBonfireName.ToString());
		PendingBonfireName = NAME_None;
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
}

namespace
{
	/** Set by New Game: the restarted level starts playing right away */
	bool GSkipTitleOnce = false;
}

void AOss_TermProjectCharacter::ShowTitleScreen()
{
	if (GSkipTitleOnce)
	{
		// restarted by NEW GAME: show the controls
		GSkipTitleOnce = false;
		ShowControlsGuide(GetWorld());
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (!LocalPlayer || !LocalPlayer->ViewportClient)
	{
		if (!PC)
		{
			GetWorldTimerManager().SetTimerForNextTick(this, &AOss_TermProjectCharacter::ShowTitleScreen);
		}
		return;
	}
	if (TitleScreen.IsValid())
	{
		return;
	}

	TitleScreen = TitleScreenWidget::Create(this, USoulsSaveGame::Load() != nullptr);
	LocalPlayer->ViewportClient->AddViewportWidgetContent(TitleScreen.ToSharedRef(), 100);

	// placeholder title music (UI sound: the game is paused under the title)
	if (!TitleMusic)
	{
		TitleMusic = UCombatAudioSubsystem::SpawnLoop2D(this, ECombatSound::TitleMusic, 0.7f, 1.5f, true);
	}

	UGameplayStatics::SetGamePaused(this, true);
	PC->SetShowMouseCursor(true);
	// no widget focus: the title's root overlay can't take keyboard focus (focusing it logged an error)
	FInputModeUIOnly InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
}

void AOss_TermProjectCharacter::CloseTitleScreen()
{
	if (TitleScreen.IsValid())
	{
		UCombatAudioSubsystem::Play2D(this, ECombatSound::MenuConfirm);	// UI sound: plays while the game is still paused
		if (TitleMusic)
		{
			TitleMusic->FadeOut(2.5f, 0.f);
			TitleMusic = nullptr;
		}
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(TitleScreen.ToSharedRef());
		}
		TitleScreen.Reset();
	}
	UGameplayStatics::SetGamePaused(this, false);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void AOss_TermProjectCharacter::StartNewGame()
{
	const bool bHadSave = UGameplayStatics::DoesSaveGameExist(USoulsSaveGame::SlotName, USoulsSaveGame::UserIndex);
	if (!bHadSave)
	{
		// nothing was loaded: this world already is a new game
		CloseTitleScreen();
		ShowControlsGuide(GetWorld());
		return;
	}
	UGameplayStatics::DeleteGameInSlot(USoulsSaveGame::SlotName, USoulsSaveGame::UserIndex);
	CloseTitleScreen();
	GSkipTitleOnce = true;
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void AOss_TermProjectCharacter::QuitFromTitle()
{
	UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()), EQuitPreference::Quit, false);
}

void AOss_TermProjectCharacter::TogglePauseMenu()
{
	if (PauseMenu.IsValid())
	{
		ClosePauseMenu();
		return;
	}
	// not over the title / other menus / while dead or travelling
	if (TitleScreen.IsValid() || LevelUpMenu.IsValid() || TravelMenu.IsValid() || bIsResting || bTravelling || Stats->IsDead())
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (!LocalPlayer || !LocalPlayer->ViewportClient)
	{
		return;
	}

	// drop held inputs so nothing keeps going after the menu closes
	bBlockHeld = false;
	StopBlocking();
	bIsSprinting = false;

	TWeakObjectPtr<AOss_TermProjectCharacter> WeakThis(this);
	TSharedRef<SPauseMenu> Menu = SNew(SPauseMenu)
		.World(GetWorld())
		.OnContinue_Lambda([WeakThis]() { if (WeakThis.IsValid()) { WeakThis->ClosePauseMenu(); } })
		.OnToTitle_Lambda([WeakThis]() { if (WeakThis.IsValid()) { WeakThis->ReturnToTitle(); } })
		.OnQuit_Lambda([WeakThis]() { if (WeakThis.IsValid()) { WeakThis->QuitFromTitle(); } });
	PauseMenu = Menu;
	LocalPlayer->ViewportClient->AddViewportWidgetContent(Menu, 90);
	UCombatAudioSubsystem::Play2D(this, ECombatSound::MenuOpen);

	UGameplayStatics::SetGamePaused(this, true);
	PC->SetShowMouseCursor(true);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Menu);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
}

void AOss_TermProjectCharacter::ClosePauseMenu()
{
	if (!PauseMenu.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(PauseMenu.ToSharedRef());
	}
	PauseMenu.Reset();
	UCombatAudioSubsystem::Play2D(this, ECombatSound::MenuClose);
	UGameplayStatics::SetGamePaused(this, false);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void AOss_TermProjectCharacter::ReturnToTitle()
{
	ClosePauseMenu();
	GSkipTitleOnce = false;
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void AOss_TermProjectCharacter::DeleteSave()
{
	const bool bDeleted = UGameplayStatics::DeleteGameInSlot(USoulsSaveGame::SlotName, USoulsSaveGame::UserIndex);
	UE_LOG(LogOss_TermProject, Display, TEXT("%s"), bDeleted ? TEXT("Save deleted (restart for a new game)") : TEXT("No save to delete"));
}

void AOss_TermProjectCharacter::RegisterMainBonfire(ABonfire* Bonfire)
{
	if (Bonfire)
	{
		MainBonfire = Bonfire;
		MainBonfireRespawn = Bonfire->GetRespawnTransform();
		bKnowsMainBonfire = true;
	}
}

bool AOss_TermProjectCharacter::CanTravelToMainBonfire() const
{
	if (!bIsResting || bIsStandingUp || bTravelling || !bKnowsMainBonfire || Stats->IsDead())
	{
		return false;
	}
	// not when already sitting at it
	return !LastBonfire || !LastBonfire->IsMainBonfire();
}

void AOss_TermProjectCharacter::ShowTravelMenu()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (TravelMenu.IsValid() || bInLevelUpMenu || !LocalPlayer || !LocalPlayer->ViewportClient)
	{
		return;
	}

	// the FireGirl vanishes when the 3 bosses are down: from then on the main bonfire levels up instead
	const UBossProgressSubsystem* Progress = GetWorld() ? GetWorld()->GetSubsystem<UBossProgressSubsystem>() : nullptr;
	const bool bCanLevelUp = bIsResting && LastBonfire && LastBonfire->IsMainBonfire() && Progress && Progress->AreAllBossesDefeated();
	const bool bCanTravel = CanTravelToMainBonfire();
	if (!bCanLevelUp && !bCanTravel)
	{
		return;
	}

	TWeakObjectPtr<AOss_TermProjectCharacter> WeakThis(this);
	static const FSlateRoundedBoxBrush Panel(FLinearColor(0.f, 0.f, 0.f, 0.75f), 12.f);
	TSharedRef<SVerticalBox> Buttons = SNew(SVerticalBox);
	if (bCanTravel)
	{
		Buttons->AddSlot().AutoHeight().HAlign(HAlign_Center)
		[
			HandDrawnUI::Button(TEXT("Travel"), 42.f, true, [WeakThis]()
			{
				if (WeakThis.IsValid())
				{
					WeakThis->TravelToMainBonfire();
				}
			})
		];
	}
	if (bCanLevelUp)
	{
		Buttons->AddSlot().AutoHeight().HAlign(HAlign_Center)
		[
			HandDrawnUI::Button(TEXT("LevelUp"), 42.f, true, [WeakThis]()
			{
				if (WeakThis.IsValid() && WeakThis->bIsResting && !WeakThis->bIsStandingUp)
				{
					WeakThis->HideTravelMenu();
					WeakThis->OpenLevelUpMenu(WeakThis->LastBonfire);
				}
			})
		];
	}
	TravelMenu = SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 140.f))
		[
			SNew(SBorder)
			.BorderImage(&Panel)
			.Padding(FMargin(30.f, 16.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 12.f)
				[
					HandDrawnUI::Image(TEXT("Bonfire"), 40.f)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					Buttons
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						HandDrawnUI::Image(TEXT("StandUp"), 24.f, FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
					[
						HandDrawnUI::Image(TEXT("KeyE"), 26.f, FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)))
					]
				]
			]
		];
	LocalPlayer->ViewportClient->AddViewportWidgetContent(TravelMenu.ToSharedRef(), 15);

	// mouse cursor for the button; keys still reach the game (E stands up)
	PC->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(InputMode);
}

void AOss_TermProjectCharacter::HideTravelMenu()
{
	if (!TravelMenu.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(TravelMenu.ToSharedRef());
	}
	TravelMenu.Reset();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (!bInLevelUpMenu)
		{
			PC->SetShowMouseCursor(false);
			PC->SetInputMode(FInputModeGameOnly());
		}
	}
}

void AOss_TermProjectCharacter::TravelToMainBonfire()
{
	if (!CanTravelToMainBonfire())
	{
		return;
	}
	HideTravelMenu();
	bTravelling = true;
	UCombatAudioSubsystem::Play2D(this, ECombatSound::TravelWhoosh);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, TravelFadeTime, FLinearColor::Black, false, true);
	}
	GetWorldTimerManager().SetTimer(TravelTimer, this, &AOss_TermProjectCharacter::ArriveAtMainBonfire, TravelFadeTime, false);
}

void AOss_TermProjectCharacter::ArriveAtMainBonfire()
{
	// the hub may have moved / streamed in since it was remembered
	if (ABonfire* Main = MainBonfire.Get())
	{
		MainBonfireRespawn = Main->GetRespawnTransform();
	}
	const FRotator Facing(0.f, MainBonfireRespawn.Rotator().Yaw, 0.f);
	TeleportTo(MainBonfireRespawn.GetLocation(), Facing);
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* C = GetController())
	{
		C->SetControlRotation(Facing);
	}

	// keep kneeling there; it becomes the respawn point
	TravelSearchTries = 0;
	AdoptMainBonfire();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, TravelFadeTime, FLinearColor::Black, false, false);
		}
	}
	bTravelling = false;

	// a finished camera fade calls APlayerCameraManager::StopAudioFade, which sets the primary volume back to 1.0
	// (even with audio fading off) and wiped the Master Volume option: re-apply it once the fade-in is over
	FTimerHandle VolumeTimer;
	GetWorldTimerManager().SetTimer(VolumeTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GameOptions::ApplyVolume(GetWorld());
	}), TravelFadeTime + 0.1f, false);
	GameOptions::ApplyVolume(GetWorld());
}

void AOss_TermProjectCharacter::AdoptMainBonfire()
{
	ABonfire* Main = MainBonfire.Get();
	if (!Main)
	{
		Main = ABonfire::FindMainBonfire(GetWorld());
	}
	if (Main)
	{
		RegisterMainBonfire(Main);
		LastBonfire = Main;
		if (bIsResting)
		{
			ShowTravelMenu();   // level up here once the 3 bosses are down
		}
		return;
	}
	// still streaming in: look again (up to ~5 s)
	if (++TravelSearchTries < 25)
	{
		GetWorldTimerManager().SetTimer(TravelTimer, this, &AOss_TermProjectCharacter::AdoptMainBonfire, 0.2f, false);
	}
}

void AOss_TermProjectCharacter::StopResting()
{
	if (!bIsResting || bIsStandingUp || bTravelling)
	{
		return;
	}
	HideTravelMenu();

	// get up; still resting (can't act, not attacked) until the animation ends
	bIsStandingUp = true;
	const float UpLength = PlayRestAnimation(RestUpAnimation, 0.1f, 0.25f);
	if (UpLength > 0.f)
	{
		GetWorldTimerManager().SetTimer(RestAnimTimer, this, &AOss_TermProjectCharacter::FinishStandingUp, FMath::Max(UpLength - 0.25f, 0.05f), false);
	}
	else
	{
		if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			AnimInstance->StopSlotAnimation(0.3f, RestSlotName);
		}
		FinishStandingUp();
	}
}

float AOss_TermProjectCharacter::PlayRestAnimation(const TSoftObjectPtr<UAnimSequenceBase>& Animation, float BlendIn, float BlendOut, int32 LoopCount)
{
	UAnimSequenceBase* Anim = KeepLoaded(Animation.LoadSynchronous());
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !AnimInstance || !AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, RestSlotName, BlendIn, BlendOut, 1.f, LoopCount))
	{
		return 0.f;
	}
	return Anim->GetPlayLength();
}

void AOss_TermProjectCharacter::PlayRestIdle()
{
	if (bIsResting && !bIsStandingUp)
	{
		PlayRestAnimation(RestIdleAnimation, 0.1f, 0.2f, 100000);
	}
}

void AOss_TermProjectCharacter::FinishStandingUp()
{
	GetWorldTimerManager().ClearTimer(RestAnimTimer);
	bIsResting = false;
	bIsStandingUp = false;
	StickMesh->SetHiddenInGame(!bStickEquipped);
	UpdateRotationMode();
}

void AOss_TermProjectCharacter::DebugDamage(float Amount)
{
	UGameplayStatics::ApplyDamage(this, Amount, GetController(), nullptr, UDamageType::StaticClass());
}

void AOss_TermProjectCharacter::DebugRestore()
{
	Stats->RestoreAll();
	RefillPotions();
}

void AOss_TermProjectCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseLevelUpMenu();

	if (StatsOverlay.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(StatsOverlay.ToSharedRef());
		}
		StatsOverlay.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void AOss_TermProjectCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// running uses stamina; running out drops to walking until the sprint key is pressed again
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bWasSprintActive = IsSprintActive();
	if (bWasSprintActive && Movement->IsMovingOnGround() && Movement->Velocity.Size2D() > 10.f && !IsBusy())
	{
		Stats->DrainStamina(SprintStaminaPerSecond, DeltaSeconds);
		if (!Stats->HasStamina())
		{
			bSprintExhausted = true;
		}
	}
	Movement->MaxWalkSpeed = bIsDrinking ? PotionWalkSpeed : (IsSprintActive() ? SprintSpeed : WalkSpeed);
	if (bWasSprintActive != IsSprintActive())
	{
		UpdateRotationMode();
	}

	UpdateAttackCamera(DeltaSeconds);

	if (IsPlayerControlled())
	{
		// capsule end at the chest so the whole body stays visible
		UpdateCameraOcclusion(GetWorld(), FollowCamera->GetComponentLocation(), GetActorLocation() + FVector(0.f, 0.f, 40.f));
	}

	if (!LockOnTarget)
	{
		return;
	}

	// drop the lock if the target is gone or too far
	if (!IsValid(LockOnTarget) || LockOnTarget->IsHidden() || !LockOnTarget->ActorHasTag(LockOnTag) || FVector::Dist(GetActorLocation(), LockOnTarget->GetActorLocation()) > LockOnBreakDistance)
	{
		ClearLockOn();
		return;
	}

	// sideways input fades out quickly: slow mouse drift never adds up to a switch
	LockOnSwitchInput = FMath::FInterpTo(LockOnSwitchInput, 0.f, DeltaSeconds, 10.f);

	float TargetRadius = 0.f;
	const FVector TargetPoint = GetLockOnPoint(LockOnTarget, &TargetRadius);

	// camera: turn toward the target, looking a bit down so the character stays in view
	if (AController* PC = GetController())
	{
		const FVector ViewOrigin = GetActorLocation() + FVector(0.f, 0.f, BaseEyeHeight);
		FRotator Desired = (TargetPoint - ViewOrigin).Rotation();
		Desired.Pitch = FMath::Clamp(Desired.Pitch + LockOnPitchOffset, -60.f, 0.f);
		Desired.Roll = 0.f;
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Desired, DeltaSeconds, LockOnCameraSpeed));
	}

	// character: keep facing the target while walking or blocking (sprinting turns toward the movement direction; rolls and attacks keep their facing)
	if (!bIsRolling && !bIsAttacking && !IsSprintActive())
	{
		FVector ToTarget = TargetPoint - GetActorLocation();
		ToTarget.Z = 0.f;
		if (!ToTarget.IsNearlyZero())
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), ToTarget.Rotation(), DeltaSeconds, LockOnTurnSpeed));
		}
	}

	// on-screen marker at the target's lock-on point (hidden while it is behind the camera)
	if (ULockOnWidget* Widget = GetLockOnWidget())
	{
		FVector2D Screen;
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (PC && PC->ProjectWorldLocationToScreen(TargetPoint, Screen, true))
		{
			Widget->ShowAt(Screen);
		}
		else
		{
			Widget->HideMarker();
		}
	}
}

void AOss_TermProjectCharacter::ToggleLockOn()
{
	if (LockOnTarget)
	{
		ClearLockOn();
		return;
	}

	LockOnTarget = FindLockOnTarget();
	if (LockOnTarget)
	{
		LockOnSwitchInput = 0.f;
		if (ULockOnWidget* Widget = GetLockOnWidget())
		{
			Widget->PlayLockPulse();
		}
		UpdateRotationMode();
	}
}

bool AOss_TermProjectCharacter::IsValidLockOnCandidate(AActor* Candidate, float Range) const
{
	if (!IsValid(Candidate) || Candidate == this || !Candidate->ActorHasTag(LockOnTag) || Candidate->IsHidden())
	{
		return false;
	}

	const FVector Point = GetLockOnPoint(Candidate);
	if (FVector::Dist(GetActorLocation(), Point) > Range)
	{
		return false;
	}

	// must be visible from the camera
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LockOnSight), false, this);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, FollowCamera->GetComponentLocation(), Point, ECC_Visibility, Params) || Hit.GetActor() == Candidate;
}

void AOss_TermProjectCharacter::SwitchLockOnTarget(float Direction)
{
	if (!LockOnTarget || FMath::IsNearlyZero(Direction))
	{
		return;
	}

	const FVector ViewLocation = FollowCamera->GetComponentLocation();
	const FVector ViewForward = FollowCamera->GetForwardVector();
	const FVector ViewRight = FollowCamera->GetRightVector();

	// horizontal screen angle of a point relative to the view direction (negative = left, positive = right)
	auto ScreenAngle = [&](const FVector& Point)
	{
		const FVector ToPoint = Point - ViewLocation;
		return FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(ToPoint, ViewRight), FVector::DotProduct(ToPoint, ViewForward)));
	};

	const float CurrentAngle = ScreenAngle(GetLockOnPoint(LockOnTarget));
	const float Side = FMath::Sign(Direction);

	AActor* Best = nullptr;
	float BestDelta = TNumericLimits<float>::Max();

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;
		if (Candidate == LockOnTarget || !IsValidLockOnCandidate(Candidate, LockOnRange))
		{
			continue;
		}

		const FVector Point = GetLockOnPoint(Candidate);
		if (FVector::DotProduct(Point - ViewLocation, ViewForward) <= 0.f)
		{
			continue; // behind the camera
		}

		// the nearest target on the flicked side
		const float Delta = (ScreenAngle(Point) - CurrentAngle) * Side;
		if (Delta > 0.5f && Delta < BestDelta)
		{
			BestDelta = Delta;
			Best = Candidate;
		}
	}

	if (Best)
	{
		LockOnTarget = Best;
		if (LockOnWidget)
		{
			LockOnWidget->PlayLockPulse();
		}
	}
}

void AOss_TermProjectCharacter::ClearLockOn()
{
	LockOnTarget = nullptr;
	LockOnMarker->SetHiddenInGame(true);
	if (LockOnWidget)
	{
		LockOnWidget->HideMarker();
	}
	UpdateRotationMode();
}

ULockOnWidget* AOss_TermProjectCharacter::GetLockOnWidget()
{
	if (!LockOnWidget && LockOnWidgetClass)
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (PC && PC->IsLocalController())
		{
			LockOnWidget = CreateWidget<ULockOnWidget>(PC, LockOnWidgetClass);
			if (LockOnWidget)
			{
				LockOnWidget->AddToViewport(15);
			}
		}
	}
	return LockOnWidget;
}

AActor* AOss_TermProjectCharacter::FindLockOnTarget() const
{
	const FVector ViewLocation = FollowCamera->GetComponentLocation();
	const FVector ViewDir = FollowCamera->GetForwardVector();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(LockOnMaxAngle));

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;
		if (!IsValidLockOnCandidate(Candidate, LockOnRange))
		{
			continue;
		}

		const FVector Point = GetLockOnPoint(Candidate);
		const FVector ToPoint = (Point - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(ViewDir, ToPoint);
		if (Dot < MinDot)
		{
			continue;
		}

		// prefer the target closest to the center of the view, then the closer one
		const float Score = (1.f - Dot) * 10000.f + FVector::Dist(GetActorLocation(), Point);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}

	return Best;
}

FVector AOss_TermProjectCharacter::GetLockOnPoint(const AActor* Target, float* OutRadius) const
{
	FVector Origin, Extent;
	Target->GetActorBounds(true, Origin, Extent);
	if (OutRadius)
	{
		*OutRadius = FMath::Min3(Extent.X, Extent.Y, Extent.Z);
	}
	return Origin;
}

void AOss_TermProjectCharacter::UpdateRotationMode()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bUseControllerDesiredRotation = false;

	// locked on (and not sprinting): Tick faces the target, so walking strafes around it
	Movement->bOrientRotationToMovement = !IsBusy() && !(LockOnTarget && !IsSprintActive());
}

void AOss_TermProjectCharacter::FaceActionDirection()
{
	if (LockOnTarget)
	{
		FVector ToTarget = GetLockOnPoint(LockOnTarget) - GetActorLocation();
		ToTarget.Z = 0.f;
		if (!ToTarget.IsNearlyZero())
		{
			SetActorRotation(ToTarget.Rotation());
			return;
		}
	}

	FaceHeldInputDirection(this, CachedMoveInput);
}
