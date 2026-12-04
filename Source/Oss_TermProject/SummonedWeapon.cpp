// Last boss summoned weapons, see SummonedWeapon.h

#include "SummonedWeapon.h"
#include "HitEffect.h"
#include "MotionTrailComponent.h"
#include "CombatAudio.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"

bool ASummonedWeapon::bDebugHits = false;

namespace
{
	/** the move's clock T (already advanced by Dt this frame) passed Edge this frame: one-shot sound cues */
	bool Crossed(float T, float Dt, float Edge)
	{
		return Dt > 0.f && T >= Edge && T - Dt < Edge;
	}

	// all times in seconds at Speed 1
	constexpr float AppearTime = 0.35f;
	constexpr float ArrowAppearTime = 0.15f;
	constexpr float VanishTime = 0.35f;

	// every move except the sword rain runs this much faster (on top of the boss's phase speed)
	constexpr float FastMoveSpeed = 1.2f;

	// SwordSweep
	constexpr float SweepWindup = 0.9f;
	constexpr float SweepTime = 0.38f;
	constexpr float SweepLinger = 0.35f;
	constexpr float SweepStartAngle = 100.f;	// deg from the boss's forward, + = its right
	constexpr float SweepPullAngle = 118.f;
	constexpr float SweepEndAngle = -112.f;

	// SwordRain
	constexpr float RainHover = 0.6f;
	constexpr float RainDrop = 0.22f;
	constexpr float RainStuck = 1.4f;
	constexpr float RainHeight = 950.f;
	constexpr float RainRadius = 150.f;
	constexpr float RainBury = 80.f;

	// SpearThrust
	constexpr float SpearAim = 0.85f;
	constexpr float SpearPause = 0.2f;
	constexpr float SpearThrust = 0.26f;
	constexpr float SpearHold = 0.35f;
	constexpr float SpearPull = 120.f;
	constexpr float SpearTurnRate = 200.f;		// deg/s while aiming

	// AxeChop
	constexpr float AxeAim = 0.95f;
	constexpr float AxePause = 0.15f;
	constexpr float AxeChop = 0.24f;
	constexpr float AxeStuck = 1.1f;
	constexpr float AxeFollowSpeed = 700.f;		// cm/s the strike point follows the player while aiming
	constexpr float AxeRadius = 200.f;

	// Arrow
	constexpr float ArrowLaunch = 0.55f;
	constexpr float ArrowLaunchDist = 500.f;
	constexpr float ArrowTurn = 0.4f;
	constexpr float ArrowSpeed = 3200.f;
	constexpr float ArrowMaxDash = 1.4f;
	constexpr float ArrowStuck = 0.8f;

	// mesh layout (cm, Scale 1; Export/Blender/scripts/props/gen_summon_weapons.py)
	constexpr float SwordBlade0 = 30.f, SwordBlade1 = 362.f;
	constexpr float SpearHead0 = 250.f, SpearHead1 = 382.f;
	constexpr float AxeHeadZ = 282.f, AxeEdge = 105.f;
	constexpr float ArrowHead0 = 30.f, ArrowHead1 = 92.f;

	float Smooth(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	float EaseOut(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * (2.f - X); }
	float EaseIn(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X; }

	FVector Horizontal(const FVector& V, const FVector& Fallback = FVector::ForwardVector)
	{
		const FVector H(V.X, V.Y, 0.f);
		return H.IsNearlyZero() ? Fallback : H.GetSafeNormal();
	}

	FVector Perpendicular(const FVector& Axis)
	{
		FVector P = FVector::CrossProduct(FVector::UpVector, Axis);
		if (P.SizeSquared() < 1e-4f)
		{
			P = FVector::CrossProduct(FVector::ForwardVector, Axis);
		}
		return P.GetSafeNormal();
	}
}

ASummonedWeapon::ASummonedWeapon()
{
	PrimaryActorTick.bCanEverTick = true;
	InitialLifeSpan = 15.f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);

	Warning = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Warning"));
	Warning->SetupAttachment(Root);
	Warning->SetUsingAbsoluteLocation(true);
	Warning->SetUsingAbsoluteRotation(true);
	Warning->SetUsingAbsoluteScale(true);
	Warning->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Warning->SetGenerateOverlapEvents(false);
	Warning->SetCanEverAffectNavigation(false);
	Warning->SetCastShadow(false);
	Warning->SetHiddenInGame(true);

	Trail = CreateDefaultSubobject<UMotionTrailComponent>(TEXT("Trail"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sword(TEXT("/Game/Characters/LastBoss/Weapons/SM_SummonSword.SM_SummonSword"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Spear(TEXT("/Game/Characters/LastBoss/Weapons/SM_SummonSpear.SM_SummonSpear"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Axe(TEXT("/Game/Characters/LastBoss/Weapons/SM_SummonAxe.SM_SummonAxe"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Arrow(TEXT("/Game/Characters/LastBoss/Weapons/SM_SummonArrow.SM_SummonArrow"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WarningMat(TEXT("/Game/Characters/LastBoss/Weapons/M_SummonWarning.M_SummonWarning"));
	SwordMesh = Sword.Object;
	SpearMesh = Spear.Object;
	AxeMesh = Axe.Object;
	ArrowMesh = Arrow.Object;
	if (Plane.Succeeded())
	{
		Warning->SetStaticMesh(Plane.Object);
	}
	if (WarningMat.Succeeded())
	{
		Warning->SetMaterial(0, WarningMat.Object);
	}
}

ASummonedWeapon* ASummonedWeapon::Summon(AActor* Boss, APawn* InTarget, const FSummonSpec& InSpec)
{
	UWorld* World = Boss ? Boss->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	const FTransform SpawnTransform(FRotator::ZeroRotator, InSpec.Origin);
	ASummonedWeapon* Weapon = World->SpawnActorDeferred<ASummonedWeapon>(ASummonedWeapon::StaticClass(), SpawnTransform, Boss,
		Cast<APawn>(Boss), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Weapon)
	{
		return nullptr;
	}
	Weapon->Spec = InSpec;
	Weapon->Spec.Speed = FMath::Max(InSpec.Speed, 0.1f) * (InSpec.Move == ESummonMove::SwordRain ? 1.f : FastMoveSpeed);
	Weapon->Spec.Scale = FMath::Max(InSpec.Scale, 0.1f);
	Weapon->Target = InTarget;
	Weapon->FinishSpawning(SpawnTransform);
	return Weapon;
}

void ASummonedWeapon::BeginPlay()
{
	Super::BeginPlay();

	UStaticMesh* Chosen = nullptr;
	switch (Spec.Move)
	{
	case ESummonMove::SwordSweep:
	case ESummonMove::SwordRain:	Chosen = SwordMesh; break;
	case ESummonMove::SpearThrust:	Chosen = SpearMesh; break;
	case ESummonMove::AxeChop:		Chosen = AxeMesh; break;
	case ESummonMove::Arrow:		Chosen = ArrowMesh; break;
	}
	Mesh->SetStaticMesh(Chosen);
	Mesh->SetRelativeScale3D(FVector(Spec.Scale));
	if (Chosen)
	{
		// the axe's cutting edge is the long side of its head
		const FBox Box = Chosen->GetBoundingBox();
		EdgeSign = (Box.Max.X >= -Box.Min.X) ? 1.f : -1.f;
	}

	// unlit-looking glow has to match the level's sun or physical auto exposure greys it out (see BossWeatherComponent)
	float SunLux = 0.f;
	for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->IsVisible())
		{
			SunLux = FMath::Max(SunLux, It->Intensity);
		}
	}
	GlowBase = FMath::Max(1.f, 1.3f * (SunLux > 0.f ? SunLux : 10.f) / PI);

	WeaponMID = Mesh->CreateDynamicMaterialInstance(0);
	if (WeaponMID)
	{
		WeaponMID->SetVectorParameterValue(TEXT("GlowColor"), GlowColor);
	}
	WarningMID = Warning->CreateDynamicMaterialInstance(0);
	if (WarningMID)
	{
		WarningMID->SetVectorParameterValue(TEXT("Color"), WarningColor);
	}

	// motion state
	Dir = Spec.Direction.GetSafeNormal();
	Point = Spec.Origin;
	switch (Spec.Move)
	{
	case ESummonMove::SwordSweep:
		Dir = Horizontal(Spec.Direction, GetActorForwardVector());
		break;
	case ESummonMove::SwordRain:
		GroundZ = FindGround(Point);
		Dir = FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector();	// edge direction
		break;
	case ESummonMove::AxeChop:
		GroundZ = FindGround(Point);
		Point.Z = GroundZ;
		Dir = Horizontal(Spec.Direction, GetActorForwardVector());
		break;
	default:
		break;
	}
	if (Dir.IsNearlyZero())
	{
		Dir = FVector::ForwardVector;
	}

	// first pose, then paint drops converging onto it, then fade in from nothing
	Age = 0.f;
	Tick(0.f);
	PaintColor = FLinearColor(FMath::FRandRange(0.f, 360.f), 0.85f, 1.f).HSVToLinearRGB();
	{
		FVector A, B;
		WeaponSpan(A, B);
		AHitEffect::SpawnPaintForm(this, A, B, (Spec.Move == ESummonMove::Arrow ? ArrowAppearTime : AppearTime) / Spec.Speed);
	}
	// glassy 'shing' as it forms (sword rain / arrows come in groups: quieter each)
	const bool bGroup = Spec.Move == ESummonMove::SwordRain || Spec.Move == ESummonMove::Arrow;
	UCombatAudioSubsystem::Play(this, ECombatSound::WeaponAppear, GetActorLocation(), bGroup ? 0.55f : 1.f, bGroup ? 1.1f : 0.9f);
	SetFade(0.f);
	SetGlow(1.f);
}

// ---------------------------------------------------------------- helpers

void ASummonedWeapon::Place(const FVector& Location, const FVector& Axis, const FVector& EdgeDir)
{
	FVector Edge = EdgeDir - Axis * FVector::DotProduct(EdgeDir, Axis);
	if (Edge.SizeSquared() < 1e-4f)
	{
		Edge = Perpendicular(Axis);
	}
	SetActorLocationAndRotation(Location, FRotationMatrix::MakeFromZX(Axis, Edge * EdgeSign).Rotator());
}

void ASummonedWeapon::Segment(float Z0, float Z1, FVector& OutA, FVector& OutB, float X) const
{
	const FVector L = GetActorLocation();
	const FVector Z = GetActorUpVector() * Spec.Scale;
	const FVector Off = GetActorForwardVector() * (X * Spec.Scale);
	OutA = L + Z * Z0 + Off;
	OutB = L + Z * Z1 + Off;
}

APawn* ASummonedWeapon::GetTarget() const
{
	APawn* P = Target.Get();
	return (P && P->CanBeDamaged()) ? P : nullptr;
}

FVector ASummonedWeapon::TargetCenter() const
{
	const APawn* P = Target.Get();
	return P ? P->GetActorLocation() : GetActorLocation() + Dir * 1000.f;
}

float ASummonedWeapon::FindGround(const FVector& At) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SummonGround), false, this);
	if (GetOwner())
	{
		Params.AddIgnoredActor(GetOwner());
	}
	if (Target.IsValid())
	{
		Params.AddIgnoredActor(Target.Get());
	}
	if (GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.f, 0.f, 400.f), At - FVector(0.f, 0.f, 3000.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return At.Z;
}

void ASummonedWeapon::Damage()
{
	APawn* P = GetTarget();
	if (bHit || !P)
	{
		return;
	}
	bHit = true;
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	// the weapon is the damage causer: blocking works when facing the weapon
	UGameplayStatics::ApplyDamage(P, Spec.Damage, OwnerPawn ? OwnerPawn->GetController() : nullptr, this, UDamageType::StaticClass());
}

bool ASummonedWeapon::SweepHit(const FVector& A, const FVector& B, float Radius)
{
	if (!bHavePrev)
	{
		PrevA = A;
		PrevB = B;
		bHavePrev = true;
	}
	const FVector A0 = PrevA, B0 = PrevB;
	PrevA = A;
	PrevB = B;

	if (bDebugHits)
	{
		DrawDebugLine(GetWorld(), A, B, FColor::Red, false, 0.5f, 0, Radius * 2.f);
	}

	const ACharacter* Player = Cast<ACharacter>(GetTarget());
	if (bHit || !Player)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	const float R = Capsule->GetScaledCapsuleRadius();
	const float H = FMath::Max(Capsule->GetScaledCapsuleHalfHeight() - R, 0.f);
	const FVector C = Player->GetActorLocation();
	const FVector C0 = C - FVector(0.f, 0.f, H), C1 = C + FVector(0.f, 0.f, H);

	const float Moved = FMath::Max((A - A0).Size(), (B - B0).Size());
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Moved / FMath::Max(Radius * 0.5f, 5.f)), 1, 32);
	for (int32 i = 1; i <= Steps; ++i)
	{
		const float T = float(i) / Steps;
		FVector P1, P2;
		FMath::SegmentDistToSegmentSafe(FMath::Lerp(A0, A, T), FMath::Lerp(B0, B, T), C0, C1, P1, P2);
		if (FVector::DistSquared(P1, P2) <= FMath::Square(Radius + R))
		{
			Damage();
			return true;
		}
	}
	return false;
}

bool ASummonedWeapon::AreaHit(const FVector& Center, float Radius)
{
	if (bDebugHits)
	{
		DrawDebugCircle(GetWorld(), Center + FVector(0.f, 0.f, 5.f), Radius, 32, FColor::Red, false, 1.f, 0, 4.f, FVector::ForwardVector, FVector::RightVector, false);
	}
	const ACharacter* Player = Cast<ACharacter>(GetTarget());
	if (bHit || !Player)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	const FVector P = Player->GetActorLocation();
	const float Feet = P.Z - Capsule->GetScaledCapsuleHalfHeight() - Center.Z;
	if (FVector::Dist2D(P, Center) <= Radius + Capsule->GetScaledCapsuleRadius() * 0.5f && Feet <= 150.f && Feet >= -150.f)
	{
		Damage();
		return true;
	}
	return false;
}

void ASummonedWeapon::ShowWarning(const FVector& Center, const FVector& Along, float Length, float Width, bool bRing, float Strength)
{
	const FVector A = Horizontal(Along);
	Warning->SetWorldLocationAndRotation(Center + FVector(0.f, 0.f, 4.f), FRotator(0.f, A.Rotation().Yaw, 0.f));
	Warning->SetWorldScale3D(FVector(Length / 100.f, Width / 100.f, 1.f));
	Warning->SetHiddenInGame(false);
	if (WarningMID)
	{
		WarningMID->SetScalarParameterValue(TEXT("Shape"), bRing ? 0.f : 1.f);
		WarningMID->SetScalarParameterValue(TEXT("Glow"), GlowBase * (0.6f + 1.4f * Strength));
		WarningMID->SetScalarParameterValue(TEXT("Opacity"), 0.35f + 0.55f * Strength);
	}
}

void ASummonedWeapon::HideWarning()
{
	Warning->SetHiddenInGame(true);
}

void ASummonedWeapon::SetFade(float Fade)
{
	if (WeaponMID)
	{
		WeaponMID->SetScalarParameterValue(TEXT("Fade"), FMath::Clamp(Fade, 0.f, 1.f));
	}
}

void ASummonedWeapon::SetGlow(float Multiplier)
{
	if (WeaponMID)
	{
		WeaponMID->SetScalarParameterValue(TEXT("Glow"), GlowBase * Multiplier);
	}
}

void ASummonedWeapon::WeaponSpan(FVector& OutA, FVector& OutB) const
{
	const UStaticMesh* M = Mesh->GetStaticMesh();
	const FBox Box = M ? M->GetBoundingBox() : FBox(FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 100.f));
	const FTransform Xf = Mesh->GetComponentTransform();
	OutA = Xf.TransformPosition(FVector(0.f, 0.f, Box.Min.Z));
	OutB = Xf.TransformPosition(FVector(0.f, 0.f, Box.Max.Z));
}

void ASummonedWeapon::SetTrail(bool bOn)
{
	if (!Trail || bOn == Trail->IsActive())
	{
		return;
	}
	if (!bOn)
	{
		Trail->End();
		return;
	}
	// mesh-local cm (the component transform carries the scale)
	switch (Spec.Move)
	{
	case ESummonMove::SwordSweep:
	case ESummonMove::SwordRain:
		Trail->Begin(Mesh, NAME_None, FVector(0.f, 0.f, SwordBlade0 + 40.f), FVector(0.f, 0.f, SwordBlade1), PaintColor, 0.8f, 0.22f);
		break;
	case ESummonMove::SpearThrust:
		// a thrust runs along its own axis: a band across the head instead
		Trail->Begin(Mesh, NAME_None, FVector(-18.f, 0.f, SpearHead1 - 20.f), FVector(18.f, 0.f, SpearHead1 - 20.f), PaintColor, 0.8f, 0.2f);
		break;
	case ESummonMove::AxeChop:
		Trail->Begin(Mesh, NAME_None, FVector(EdgeSign * 20.f, 0.f, AxeHeadZ), FVector(EdgeSign * AxeEdge, 0.f, AxeHeadZ), PaintColor, 0.85f, 0.22f);
		break;
	case ESummonMove::Arrow:
		// thin streak of light behind the head
		Trail->Begin(Mesh, NAME_None, FVector(-6.f, 0.f, ArrowHead0), FVector(6.f, 0.f, ArrowHead0), FLinearColor(1.f, 0.95f, 0.85f), 0.9f, 0.15f);
		break;
	}
}

void ASummonedWeapon::Vanish()
{
	if (VanishAge < 0.f)
	{
		VanishAge = Age;
		HideWarning();
	}
}

// ---------------------------------------------------------------- per frame

void ASummonedWeapon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Dt = DeltaSeconds * Spec.Speed;
	Age += Dt;

	if (VanishAge >= 0.f)
	{
		if (!bDripDone)
		{
			// melts into dripping paint
			bDripDone = true;
			SetTrail(false);
			FVector A, B;
			WeaponSpan(A, B);
			AHitEffect::SpawnPaintDrip(this, A, B);
		}
		const float F = 1.f - (Age - VanishAge) / VanishTime;
		SetFade(F);
		if (F <= 0.f)
		{
			Destroy();
		}
		return;
	}

	const float In = FMath::Clamp(Age / (Spec.Move == ESummonMove::Arrow ? ArrowAppearTime : AppearTime), 0.f, 1.f);
	if (DeltaSeconds > 0.f)
	{
		SetFade(In);
	}
	Mesh->SetRelativeScale3D(FVector(Spec.Scale * FMath::Lerp(0.6f, 1.f, EaseOut(In))));

	switch (Spec.Move)
	{
	case ESummonMove::SwordSweep:	TickSwordSweep(Age, Dt); break;
	case ESummonMove::SwordRain:	TickSwordRain(Age, Dt); break;
	case ESummonMove::SpearThrust:	TickSpear(Age, Dt); break;
	case ESummonMove::AxeChop:		TickAxe(Age, Dt); break;
	case ESummonMove::Arrow:		TickArrow(Age, Dt); break;
	}
}

void ASummonedWeapon::TickSwordSweep(float T, float DeltaSeconds)
{
	// lying flat at sweep height beside the boss, pulled back, then swept through the front in one fast arc
	const float Wind = SweepWindup + Spec.Delay;
	float Angle;
	bool bStriking = false;
	if (Crossed(T, DeltaSeconds, Wind))
	{
		UCombatAudioSubsystem::Play(this, ECombatSound::BladeSweep, GetActorLocation(), 1.5f);
	}
	if (T < Wind)
	{
		Angle = FMath::Lerp(SweepStartAngle, SweepPullAngle, Smooth(T / Wind));
		SetGlow(1.f + 1.5f * Smooth((T - (Wind - 0.3f)) / 0.3f));
	}
	else if (T < Wind + SweepTime)
	{
		Angle = FMath::Lerp(SweepPullAngle, SweepEndAngle, Smooth((T - Wind) / SweepTime));
		bStriking = true;
		SetGlow(2.5f);
	}
	else
	{
		Angle = SweepEndAngle;
		SetGlow(FMath::Lerp(2.5f, 1.f, Smooth((T - Wind - SweepTime) / SweepLinger)));
		if (T > Wind + SweepTime + SweepLinger)
		{
			Vanish();
		}
	}
	const float Sign = Spec.bMirror ? -1.f : 1.f;
	const FVector D = Dir.RotateAngleAxis(Angle * Sign, FVector::UpVector);
	const FVector Next = Dir.RotateAngleAxis((Angle - 2.f) * Sign, FVector::UpVector);	// the way the blade moves
	Place(Spec.Origin, D, Next - D);

	SetTrail(bStriking);
	if (bStriking || (T >= Wind + SweepTime && T < Wind + SweepTime + 0.05f))
	{
		FVector A, B;
		Segment(SwordBlade0, SwordBlade1, A, B);
		SweepHit(A, B, 32.f * Spec.Scale);
	}
	else
	{
		ResetSweep();
	}
}

void ASummonedWeapon::TickSwordRain(float T, float DeltaSeconds)
{
	// hovering point-down high above the ring, then dropping into the ground
	const FVector Ground(Point.X, Point.Y, GroundZ);
	const float Hover = RainHover + Spec.Delay;
	const float FinalHeight = SwordBlade1 * Spec.Scale - RainBury;		// grip height when the tip is buried
	float Height;
	if (Crossed(T, DeltaSeconds, Hover))
	{
		UCombatAudioSubsystem::Play(this, ECombatSound::SwordWhistle, GetActorLocation(), 0.7f);
	}
	if (T < Hover)
	{
		Height = RainHeight + 25.f * FMath::Sin(T * 3.f + Point.X * 0.01f);
		const float S = Smooth(T / Hover);
		ShowWarning(Ground, Dir, RainRadius * 2.f * Spec.Scale, RainRadius * 2.f * Spec.Scale, true, S);
		SetGlow(1.f + 1.5f * Smooth((T - (Hover - 0.3f)) / 0.3f));
		ResetSweep();
	}
	else if (T < Hover + RainDrop)
	{
		const float Start = RainHeight + 25.f * FMath::Sin(Hover * 3.f + Point.X * 0.01f);
		Height = FMath::Lerp(Start, FinalHeight, EaseIn((T - Hover) / RainDrop));
		ShowWarning(Ground, Dir, RainRadius * 2.f * Spec.Scale, RainRadius * 2.f * Spec.Scale, true, 1.f);
		SetGlow(2.5f);
	}
	else
	{
		Height = FinalHeight;
		if (!bImpactDone)
		{
			bImpactDone = true;
			HideWarning();
			SetTrail(false);
			UCombatAudioSubsystem::Play(this, ECombatSound::BladeImpact, Ground, 1.f);
			AHitEffect::SpawnPaintImpact(this, Ground, RainRadius * Spec.Scale, GetOwner());
			Place(Ground + FVector(0.f, 0.f, Height), -FVector::UpVector, Dir);
			FVector A, B;
			Segment(SwordBlade0 + 120.f, SwordBlade1, A, B);
			SweepHit(A, B, 30.f * Spec.Scale);
			AreaHit(Ground, RainRadius * Spec.Scale);
		}
		SetGlow(FMath::Lerp(2.5f, 1.f, Smooth((T - Hover - RainDrop) / 0.5f)));
		if (T > Hover + RainDrop + RainStuck)
		{
			Vanish();
		}
		return;
	}
	Place(Ground + FVector(0.f, 0.f, Height), -FVector::UpVector, Dir);
	SetTrail(T >= Hover);
	if (T >= Hover)
	{
		FVector A, B;
		Segment(SwordBlade0 + 120.f, SwordBlade1, A, B);
		SweepHit(A, B, 30.f * Spec.Scale);
	}
}

void ASummonedWeapon::TickSpear(float T, float DeltaSeconds)
{
	// beside the boss, turning to the player and drawing back; locks, pauses, then one straight thrust
	const float Aim = SpearAim + Spec.Delay;
	const FVector Side = Perpendicular(Dir);
	float Offset;
	bool bStriking = false;
	if (Crossed(T, DeltaSeconds, Aim + SpearPause))
	{
		UCombatAudioSubsystem::Play(this, ECombatSound::SpearThrust, GetActorLocation(), 1.4f);
	}
	if (T < Aim)
	{
		if (DeltaSeconds > 0.f)
		{
			const FVector Want = (TargetCenter() - Point).GetSafeNormal();
			if (!Want.IsNearlyZero())
			{
				Dir = FMath::VInterpNormalRotationTo(Dir, Want, DeltaSeconds, SpearTurnRate);
			}
		}
		Offset = -SpearPull * Smooth(T / Aim);
		Reach = FMath::Clamp(FVector::Dist(Point, TargetCenter()) + 500.f, 900.f, 2200.f);
		SetGlow(1.f);
	}
	else if (T < Aim + SpearPause)
	{
		Offset = -SpearPull;
		SetGlow(1.f + 1.5f * Smooth((T - Aim) / SpearPause));
	}
	else if (T < Aim + SpearPause + SpearThrust)
	{
		Offset = FMath::Lerp(-SpearPull, Reach, EaseOut((T - Aim - SpearPause) / SpearThrust));
		bStriking = true;
		SetGlow(2.5f);
	}
	else
	{
		Offset = Reach;
		bStriking = T < Aim + SpearPause + SpearThrust + 0.08f;
		if (T > Aim + SpearPause + SpearThrust + SpearHold)
		{
			Vanish();
		}
	}
	Place(Point + Dir * Offset, Dir, Side);
	SetTrail(bStriking);

	if (bStriking)
	{
		FVector A, B;
		Segment(SpearHead0, SpearHead1, A, B);
		SweepHit(A, B, 30.f * Spec.Scale);
	}
	else
	{
		ResetSweep();
	}
}

void ASummonedWeapon::TickAxe(float T, float DeltaSeconds)
{
	// handle butt behind the strike point, head raised; the point follows the player until it locks, then the chop
	const float Aim = AxeAim + Spec.Delay;
	if (T < Aim && DeltaSeconds > 0.f)
	{
		if (const APawn* P = GetTarget())
		{
			FVector Want = P->GetActorLocation();
			Want.Z = Point.Z;
			const FVector Step = Want - Point;
			const float Max = AxeFollowSpeed * DeltaSeconds;
			Point += Step.Size() > Max ? Step.GetSafeNormal() * Max : Step;
			Point.Z = FindGround(Point);
		}
	}

	float Theta;		// deg from straight up toward Dir
	bool bStriking = false;
	if (Crossed(T, DeltaSeconds, Aim + AxePause))
	{
		// the head coming down: a deep heavy swing
		UCombatAudioSubsystem::Play(this, ECombatSound::SwingHeavy, Point + FVector(0.f, 0.f, 200.f), 1.4f, 0.55f);
	}
	if (T < Aim)
	{
		Theta = FMath::Lerp(-25.f, -80.f, Smooth(T / Aim));
		SetGlow(1.f);
	}
	else if (T < Aim + AxePause)
	{
		Theta = -80.f;
		SetGlow(1.f + 1.5f * Smooth((T - Aim) / AxePause));
	}
	else if (T < Aim + AxePause + AxeChop)
	{
		Theta = FMath::Lerp(-80.f, 90.f, EaseIn((T - Aim - AxePause) / AxeChop));
		bStriking = true;
		SetGlow(2.5f);
	}
	else
	{
		Theta = 90.f;
		if (!bImpactDone)
		{
			bImpactDone = true;
			HideWarning();
			UCombatAudioSubsystem::Play(this, ECombatSound::AxeChop, Point, 1.6f);
			AHitEffect::SpawnPaintImpact(this, Point, AxeRadius * Spec.Scale, GetOwner());
			AreaHit(Point, AxeRadius * Spec.Scale);
		}
		SetGlow(FMath::Lerp(2.5f, 1.f, Smooth((T - Aim - AxePause - AxeChop) / 0.5f)));
		if (T > Aim + AxePause + AxeChop + AxeStuck)
		{
			Vanish();
		}
	}

	const float R = FMath::DegreesToRadians(Theta);
	const FVector Handle = FVector::UpVector * FMath::Cos(R) + Dir * FMath::Sin(R);
	const FVector Motion = -FVector::UpVector * FMath::Sin(R) + Dir * FMath::Cos(R);
	const FVector Pivot = Point - Dir * (AxeHeadZ * Spec.Scale) + FVector::UpVector * ((AxeEdge - 10.f) * Spec.Scale);
	Place(Pivot, Handle, Motion);
	SetTrail(bStriking);

	if (bStriking)
	{
		// along the head, from the handle to the cutting edge
		const FVector HeadCenter = Pivot + Handle * (AxeHeadZ * Spec.Scale);
		SweepHit(HeadCenter + Motion * (20.f * Spec.Scale), HeadCenter + Motion * (AxeEdge * Spec.Scale), 45.f * Spec.Scale);
	}
	else
	{
		ResetSweep();
	}
}

void ASummonedWeapon::TickArrow(float T, float DeltaSeconds)
{
	// out from the hand, slowing down; turns to the player; dashes in a straight line and sticks where it lands
	const float TurnEnd = ArrowLaunch + ArrowTurn + Spec.Delay;
	if (bStuck)
	{
		StuckAge += DeltaSeconds;
		SetGlow(1.f);
		if (StuckAge > ArrowStuck)
		{
			Vanish();
		}
		return;
	}

	if (T < ArrowLaunch)
	{
		const FVector L = Spec.Direction.GetSafeNormal();
		Place(Point + L * (ArrowLaunchDist * EaseOut(T / ArrowLaunch)), L, Perpendicular(L));
		Dir = L;
		ResetSweep();
		return;
	}
	if (T < TurnEnd)
	{
		const FVector Here = GetActorLocation();
		if (DeltaSeconds > 0.f)
		{
			const FVector Want = (TargetCenter() - Here).GetSafeNormal();
			if (!Want.IsNearlyZero())
			{
				Dir = FMath::VInterpNormalRotationTo(Dir, Want, DeltaSeconds, 540.f);
			}
		}
		Place(Here, Dir, Perpendicular(Dir));
		SetGlow(1.f + 1.5f * Smooth((T - (TurnEnd - 0.25f)) / 0.25f));
		ResetSweep();
		return;
	}
	if (!bLocked)
	{
		// exact aim at the moment it leaves (no homing afterwards: roll sideways)
		bLocked = true;
		UCombatAudioSubsystem::Play(this, ECombatSound::ArrowWhiz, GetActorLocation(), 0.9f);
		const FVector Want = (TargetCenter() - GetActorLocation()).GetSafeNormal();
		if (!Want.IsNearlyZero())
		{
			Dir = Want;
		}
	}
	SetGlow(2.5f);

	const FVector From = GetActorLocation();
	const FVector To = From + Dir * (ArrowSpeed * DeltaSeconds);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SummonArrow), false, this);
	if (GetOwner())
	{
		Params.AddIgnoredActor(GetOwner());
	}
	const FVector TipOff = Dir * (ArrowHead1 * Spec.Scale);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From + TipOff, To + TipOff, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		Place(Hit.ImpactPoint - TipOff + Dir * 25.f, Dir, Perpendicular(Dir));
		bStuck = true;
		SetTrail(false);
		UCombatAudioSubsystem::Play(this, ECombatSound::ArrowImpact, Hit.ImpactPoint, 0.9f);
		AHitEffect::SpawnPaintSplash(this, Hit.ImpactPoint, Hit.ImpactNormal);
	}
	else
	{
		Place(To, Dir, Perpendicular(Dir));
		SetTrail(true);
	}
	FVector A, B;
	Segment(ArrowHead0, ArrowHead1, A, B);
	SweepHit(A, B, 25.f * Spec.Scale);

	if (T > TurnEnd + ArrowMaxDash)
	{
		Vanish();
	}
}
