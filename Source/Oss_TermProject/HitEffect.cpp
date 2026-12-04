// Card particle effects, see HitEffect.h

#include "HitEffect.h"
#include "EnemyCharacter.h"
#include "CombatFXComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"

namespace HitFX
{
	// atlas cells (gen_hit_fx.py)
	constexpr uint8 Star = 0, Dust = 1, Spark = 2, Ring = 3, Chip = 4, Fluff = 5, Cloth = 6, Glow = 7;
	constexpr uint8 Splat = 8, Droplet = 9, Daub = 10, Tear = 11;
	constexpr uint8 NoBits = 255;

	/** the last boss's paints */
	const FLinearColor Paints[] = {
		FLinearColor(0.85f, 0.08f, 0.12f),	// red
		FLinearColor(0.1f, 0.3f, 0.9f),		// blue
		FLinearColor(1.f, 0.75f, 0.05f),	// yellow
		FLinearColor(0.15f, 0.7f, 0.25f),	// green
		FLinearColor(0.55f, 0.15f, 0.8f),	// purple
		FLinearColor(1.f, 0.4f, 0.05f),		// orange
		FLinearColor(1.f, 0.35f, 0.6f),		// pink
		FLinearColor(0.1f, 0.75f, 0.9f),	// cyan
	};
	FLinearColor RandomPaint() { return Paints[FMath::RandRange(0, UE_ARRAY_COUNT(Paints) - 1)]; }

	const FLinearColor DustColor(0.62f, 0.56f, 0.47f);
	const FLinearColor WoodColor(0.5f, 0.32f, 0.16f);
	const FLinearColor SparkColor(1.f, 0.55f, 0.18f);
	const FLinearColor FluffColor(0.95f, 0.93f, 0.88f);
	const FLinearColor RockColor(0.42f, 0.4f, 0.37f);

	/** how the ground's surface dusts (surface types from DefaultEngine.ini: 1 Grass 2 Dirt 3 Stone 4 Snow 5 Leaves 6 Sand 7 Water) */
	struct FSurfaceStyle
	{
		FLinearColor Dust;
		float Size;			// dust card size multiplier
		float Count;		// dust count multiplier
		uint8 BitCell;		// small debris (NoBits = none)
		FLinearColor BitColor;
		float BitCount;
		float BitGravity;
		float BitDrag;
	};

	FSurfaceStyle StyleFor(uint8 Surface)
	{
		switch (Surface)
		{
		case 1: return { FLinearColor(0.45f, 0.43f, 0.32f), 0.8f, 0.6f, Chip, FLinearColor(0.22f, 0.42f, 0.1f), 1.5f, 500.f, 2.5f };	// grass clippings
		case 2: return { FLinearColor(0.5f, 0.4f, 0.29f), 1.f, 1.f, Chip, FLinearColor(0.32f, 0.24f, 0.16f), 0.7f, 900.f, 1.f };	// dirt clods
		case 4: return { FLinearColor(0.93f, 0.95f, 0.98f), 1.25f, 1.4f, Fluff, FLinearColor(0.95f, 0.97f, 1.f), 1.2f, 700.f, 2.f };	// snow clumps
		case 5: return { FLinearColor(0.5f, 0.38f, 0.25f), 0.9f, 0.8f, Chip, FLinearColor(0.8f, 0.36f, 0.08f), 2.f, 250.f, 3.5f };	// fluttering leaves
		case 6: return { FLinearColor(0.78f, 0.68f, 0.5f), 1.2f, 1.3f, NoBits, FLinearColor::White, 0.f, 0.f, 0.f };
		case 7: return { FLinearColor(0.75f, 0.85f, 0.95f), 0.9f, 0.8f, Spark, FLinearColor(0.8f, 0.9f, 1.f), 2.f, 1100.f, 0.5f };	// droplets
		default: return { FLinearColor(0.58f, 0.56f, 0.52f), 0.8f, 0.7f, Chip, RockColor, 0.4f, 1000.f, 0.8f };					// stone / unknown
		}
	}

	/** visible body of an actor (same filter as the death smoke) */
	FBox BodyBounds(const AActor* Actor)
	{
		FBox Body(ForceInit);
		if (!Actor)
		{
			return Body;
		}
		TInlineComponentArray<UPrimitiveComponent*> Prims(Actor);
		for (const UPrimitiveComponent* Prim : Prims)
		{
			if (!Prim || !Prim->IsRegistered() || !Prim->IsVisible() || Prim->bHiddenInGame || Prim->IsA<UInstancedStaticMeshComponent>())
			{
				continue;
			}
			if (!Prim->IsA<UStaticMeshComponent>() && !Prim->IsA<USkeletalMeshComponent>())
			{
				continue;
			}
			const FString Name = Prim->GetName();
			if (Name.StartsWith(TEXT("HealthBar")) || Name.StartsWith(TEXT("LockOn")) || Name.StartsWith(TEXT("FogPuff")))
			{
				continue;
			}
			Body += Prim->Bounds.GetBox();
		}
		if (!Body.IsValid)
		{
			Body = FBox::BuildAABB(Actor->GetActorLocation(), FVector(40.f, 40.f, 90.f));
		}
		return Body;
	}

	/** ground under P: point, normal, surface type */
	bool Ground(const UWorld* World, const FVector& P, const AActor* Ignore, FVector& OutPoint, FVector& OutNormal, uint8& OutSurface)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HitFXGround), false, Ignore);
		Params.bReturnPhysicalMaterial = true;
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0))
		{
			Params.AddIgnoredActor(Player);
		}
		FHitResult Hit;
		if (World && World->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 150.f), P - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
		{
			OutPoint = Hit.ImpactPoint;
			OutNormal = Hit.ImpactNormal;
			const UPhysicalMaterial* PM = Hit.PhysMaterial.Get();
			OutSurface = PM ? uint8(PM->SurfaceType.GetValue()) : 0;
			return true;
		}
		OutPoint = P;
		OutNormal = FVector::UpVector;
		OutSurface = 0;
		return false;
	}
}

AHitEffect::AHitEffect()
{
	PrimaryActorTick.bCanEverTick = true;

	auto MakeCards = [this](const TCHAR* Name, const TCHAR* MaterialPath)
	{
		UInstancedStaticMeshComponent* ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetGenerateOverlapEvents(false);
		ISM->SetCastShadow(false);
		ISM->SetCanEverAffectNavigation(false);
		ISM->SetUsingAbsoluteLocation(true);
		ISM->SetUsingAbsoluteRotation(true);
		ISM->SetUsingAbsoluteScale(true);
		ISM->NumCustomDataFloats = 5;
		ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
		if (Plane.Succeeded())
		{
			ISM->SetStaticMesh(Plane.Object);
		}
		ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(MaterialPath);
		if (Mat.Succeeded())
		{
			ISM->SetMaterial(0, Mat.Object);
		}
		return ISM;
	};
	Glows = MakeCards(TEXT("Glows"), TEXT("/Game/Effects/Hit/M_HitFX_Add.M_HitFX_Add"));
	RootComponent = Glows;
	Bits = MakeCards(TEXT("Bits"), TEXT("/Game/Effects/Hit/M_HitFX_Bits.M_HitFX_Bits"));
	Bits->SetupAttachment(Glows);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlashMat(TEXT("/Game/Effects/Hit/M_HitFlash.M_HitFlash"));
	if (FlashMat.Succeeded())
	{
		FlashMaterial = FlashMat.Object;
	}
}

float AHitEffect::GetUnlitBrightness(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return 1.f;
	}

	// white Lambert surface ~ sun lux / pi (+ some sky); re-read every few seconds (weather may change the sun)
	static TWeakObjectPtr<UWorld> CachedWorld;
	static float CachedTime = -100.f;
	static float Cached = 1.f;
	const float Now = World->GetRealTimeSeconds();
	if (CachedWorld.Get() != World || Now - CachedTime > 3.f || Now < CachedTime)
	{
		float SunLux = 0.f;
		for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
		{
			if (It->GetWorld() == World && It->IsVisible())
			{
				SunLux = FMath::Max(SunLux, It->Intensity);
			}
		}
		if (SunLux <= 0.f)
		{
			SunLux = 10.f;
		}
		Cached = FMath::Max(1.f, 1.3f * SunLux / PI);
		CachedWorld = World;
		CachedTime = Now;
	}
	return Cached;
}

AHitEffect* AHitEffect::SpawnAt(const UObject* WorldContext, const FVector& At)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AHitEffect>(AHitEffect::StaticClass(), FTransform(At), Params);
}

// ---------------------------------------------------------------- combat impacts

AHitEffect* AHitEffect::Spawn(const UObject* WorldContext, EHitFX Type, const FVector& At, const FVector& InDir, float Scale, AActor* Victim)
{
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}

	using namespace HitFX;
	const float S = FMath::Max(Scale, 0.1f);
	const FVector Dir = InDir.IsNearlyZero() ? FVector::UpVector : InDir.GetSafeNormal();

	auto Flash = [&](const FLinearColor& C, float Size, float Life = 0.12f)
	{
		FEmit E;
		E.Cell = Star; E.bGlow = true; E.Color = C; E.At = At;
		E.Size = FVector2D(Size, Size * 1.15f) * S; E.Grow = 1.35f; E.Life = FVector2D(Life, Life * 1.1f);
		FX->Emit(E);
		E.Cell = Glow; E.Color = C * 0.35f; E.Size = FVector2D(Size, Size) * 0.9f * S; E.Grow = 1.6f; E.Life = FVector2D(Life * 1.5f, Life * 1.6f);
		FX->Emit(E);
	};
	auto Sparks = [&](int32 Count, const FLinearColor& C, const FVector& D, float Spread, float Speed = 1.f)
	{
		FEmit E;
		E.Count = FMath::RoundToInt(Count * FMath::Sqrt(S)); E.Cell = Spark; E.bGlow = true; E.Color = C; E.At = At;
		E.Dir = D; E.Spread = Spread; E.Speed = FVector2D(500.f, 1100.f) * Speed * S; E.Size = FVector2D(3.f, 5.f) * S; E.Grow = 0.6f;
		E.Life = FVector2D(0.16f, 0.32f); E.Gravity = 900.f; E.Drag = 2.f; E.Stretch = 0.045f;
		FX->Emit(E);
	};
	auto EmitDust = [&](int32 Count)
	{
		FEmit E;
		E.Count = Count; E.Cell = HitFX::Dust; E.Color = DustColor; E.At = At; E.Dir = Dir; E.Spread = 0.85f;
		E.Speed = FVector2D(80.f, 200.f) * S; E.Size = FVector2D(18.f, 28.f) * S; E.Grow = 2.2f; E.Life = FVector2D(0.35f, 0.55f);
		E.Gravity = -30.f; E.Drag = 4.f;
		FX->Emit(E);
	};
	auto Chips = [&](int32 Count)
	{
		FEmit E;
		E.Count = Count; E.Cell = Chip; E.Color = WoodColor; E.At = At; E.Dir = (Dir + FVector(0.f, 0.f, 0.4f)).GetSafeNormal(); E.Spread = 0.6f;
		E.Speed = FVector2D(300.f, 550.f) * S; E.Size = FVector2D(5.f, 9.f) * S; E.Life = FVector2D(0.45f, 0.7f); E.Gravity = 980.f; E.Drag = 1.5f;
		FX->Emit(E);
	};
	auto RingBurst = [&](const FLinearColor& C, float Size, float Grow, float Life)
	{
		FEmit E;
		E.Cell = Ring; E.bGlow = true; E.Color = C; E.At = At; E.Size = FVector2D(Size, Size) * S; E.Grow = Grow; E.Life = FVector2D(Life, Life);
		FX->Emit(E);
	};

	FLinearColor FlashColor = FLinearColor::White;
	float FlashStrength = 0.f;
	const bool bEnemyHit = Type == EHitFX::EnemyHitWood || Type == EHitFX::EnemyHitIron || Type == EHitFX::EnemyHitFist;
	switch (Type)
	{
	case EHitFX::EnemyHitWood:
		Flash(FLinearColor(1.f, 0.9f, 0.7f) * 3.f, 75.f);
		EmitDust(6);
		Chips(7);
		FlashStrength = 0.9f;
		break;
	case EHitFX::EnemyHitIron:
		Flash(FLinearColor(0.85f, 0.92f, 1.f) * 4.f, 90.f);
		Sparks(12, SparkColor * 5.f, Dir, 0.7f);
		EmitDust(3);
		FlashStrength = 1.f;
		break;
	case EHitFX::EnemyHitFist:
		Flash(FLinearColor(1.f, 0.95f, 0.85f) * 2.f, 55.f);
		EmitDust(5);
		FlashStrength = 0.7f;
		break;
	case EHitFX::PlayerHurt:
		Flash(FLinearColor(1.f, 0.3f, 0.12f) * 3.f, 80.f);
		Sparks(6, SparkColor * 4.f, Dir, 0.8f, 0.8f);
		EmitDust(4);
		FlashColor = FLinearColor(1.f, 0.15f, 0.08f);
		FlashStrength = 0.6f;
		break;
	case EHitFX::BlockWood:
		Flash(FLinearColor(1.f, 0.95f, 0.8f) * 2.f, 55.f);
		EmitDust(6);
		Chips(4);
		break;
	case EHitFX::BlockIron:
		Flash(FLinearColor(0.9f, 0.95f, 1.f) * 3.5f, 70.f);
		Sparks(12, SparkColor * 5.f, Dir, 0.75f);
		break;
	case EHitFX::PerfectBlock:
	{
		const FLinearColor Gold(1.f, 0.75f, 0.3f);
		Flash(Gold * 5.f, 100.f, 0.16f);
		RingBurst(Gold * 3.f, 35.f, 5.f, 0.3f);
		Sparks(16, Gold * 5.f, Dir, 1.f);
		break;
	}
	case EHitFX::GuardBreak:
		Flash(FLinearColor(1.f, 0.6f, 0.3f) * 4.f, 120.f, 0.15f);
		RingBurst(FLinearColor(1.f, 0.35f, 0.15f) * 2.f, 40.f, 3.5f, 0.28f);
		Sparks(20, SparkColor * 5.f, Dir, 0.9f, 1.1f);
		EmitDust(8);
		break;
	case EHitFX::Deflect:
		Flash(FLinearColor(0.9f, 0.95f, 1.f) * 3.f, 55.f);
		Sparks(9, SparkColor * 5.f, -Dir, 0.8f);			// thrown back toward the attacker
		break;
	}

	// plush enemies spill stuffing and bits of fabric
	if (bEnemyHit && Cast<AEnemyCharacter>(Victim))
	{
		FLinearColor ClothColor(0.5f, 0.34f, 0.22f);			// bear
		TInlineComponentArray<USkeletalMeshComponent*> Skels(Victim);
		for (const USkeletalMeshComponent* Skel : Skels)
		{
			if (Skel->GetSkeletalMeshAsset() && Skel->GetSkeletalMeshAsset()->GetName().Contains(TEXT("Bunny")))
			{
				ClothColor = FLinearColor(0.92f, 0.88f, 0.84f);
			}
		}
		FEmit E;
		E.Count = FMath::RoundToInt(6 * S); E.Cell = Fluff; E.Color = FluffColor; E.At = At;
		E.Dir = (Dir + FVector(0.f, 0.f, 0.6f)).GetSafeNormal(); E.Spread = 0.9f;
		E.Speed = FVector2D(150.f, 320.f) * S; E.Size = FVector2D(8.f, 14.f) * S; E.Grow = 1.3f; E.Life = FVector2D(0.7f, 1.f);
		E.Gravity = 250.f; E.Drag = 3.f;
		FX->Emit(E);
		E.Count = FMath::RoundToInt(3 * S); E.Cell = Cloth; E.Color = ClothColor; E.Spread = 0.8f;
		E.Speed = FVector2D(200.f, 380.f) * S; E.Size = FVector2D(7.f, 10.f) * S; E.Grow = 1.f; E.Life = FVector2D(0.6f, 0.9f);
		E.Gravity = 500.f; E.Drag = 2.5f;
		FX->Emit(E);
	}

	FX->Build();
	if (Victim && FlashStrength > 0.f)
	{
		FX->StartFlash(Victim, FlashColor, FlashStrength, 0.16f);
	}
	return FX;
}

// ---------------------------------------------------------------- ground dust

AHitEffect* AHitEffect::SpawnSurfaceDust(const UObject* WorldContext, const FVector& At, const FVector& Normal, uint8 Surface, EDustKind Kind,
	const FVector& InDir, float Strength)
{
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	using namespace HitFX;
	const FSurfaceStyle Style = StyleFor(Surface);
	const FVector Up = Normal.IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
	FVector Back = -InDir;
	Back -= Up * FVector::DotProduct(Back, Up);
	Back = Back.GetSafeNormal();
	const float S = FMath::Clamp(Strength, 0.3f, 3.f);

	FEmit Puff;
	Puff.Cell = HitFX::Dust; Puff.Color = Style.Dust; Puff.At = At + Up * 4.f; Puff.Normal = Up;
	Puff.Gravity = -15.f; Puff.Drag = 3.f; Puff.Grow = 2.2f;
	FEmit Debris;
	Debris.Cell = Style.BitCell; Debris.Color = Style.BitColor; Debris.At = At + Up * 3.f; Debris.Normal = Up;
	Debris.Gravity = Style.BitGravity; Debris.Drag = Style.BitDrag; Debris.Size = FVector2D(3.f, 5.f);
	Debris.Life = FVector2D(0.4f, 0.65f);
	if (Style.BitCell == Spark)
	{
		Debris.Stretch = 0.025f;
	}

	switch (Kind)
	{
	case EDustKind::Step:
		Puff.Count = FMath::Max(1, FMath::RoundToInt(2 * Style.Count));
		Puff.Dir = (Back + Up * 0.6f).GetSafeNormal(); Puff.Spread = 0.5f;
		Puff.Speed = FVector2D(40.f, 110.f); Puff.Size = FVector2D(10.f, 16.f) * Style.Size; Puff.Life = FVector2D(0.45f, 0.7f);
		Debris.Count = FMath::RoundToInt(1.f * Style.BitCount);
		Debris.Dir = (Back + Up).GetSafeNormal(); Debris.Spread = 0.5f; Debris.Speed = FVector2D(120.f, 220.f);
		break;
	case EDustKind::Roll:
		Puff.Count = FMath::Max(1, FMath::RoundToInt(3 * Style.Count));
		Puff.Dir = (Back + Up * 0.5f).GetSafeNormal(); Puff.Spread = 0.7f; Puff.Extent = FVector(10.f, 10.f, 3.f);
		Puff.Speed = FVector2D(60.f, 150.f); Puff.Size = FVector2D(14.f, 22.f) * Style.Size; Puff.Life = FVector2D(0.5f, 0.8f);
		Debris.Count = FMath::RoundToInt(2.f * Style.BitCount);
		Debris.Dir = (Back + Up).GetSafeNormal(); Debris.Spread = 0.6f; Debris.Speed = FVector2D(140.f, 260.f);
		break;
	case EDustKind::Land:
		Puff.Count = FMath::Max(2, FMath::RoundToInt((5.f + 5.f * S) * Style.Count));
		Puff.bRadial = true; Puff.RingRadius = 15.f; Puff.UpBias = 0.25f;
		Puff.Speed = FVector2D(120.f, 260.f) * FMath::Sqrt(S); Puff.Size = FVector2D(16.f, 26.f) * Style.Size; Puff.Grow = 2.4f;
		Puff.Life = FVector2D(0.55f, 0.85f); Puff.Drag = 3.5f;
		Debris.Count = FMath::RoundToInt(3.f * S * Style.BitCount);
		Debris.bRadial = true; Debris.UpBias = 0.8f; Debris.Speed = FVector2D(150.f, 300.f);
		break;
	}
	FX->Emit(Puff);
	if (Style.BitCell != NoBits && Debris.Count > 0)
	{
		FX->Emit(Debris);
	}
	FX->Build();
	return FX;
}

AHitEffect* AHitEffect::SpawnGroundImpact(const UObject* WorldContext, const FVector& InAt, float Radius, float Strength, const AActor* Ignore)
{
	using namespace HitFX;
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	FVector At, Normal;
	uint8 Surface;
	HitFX::Ground(World, InAt, Ignore, At, Normal, Surface);
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	const FSurfaceStyle Style = StyleFor(Surface);
	const float S = FMath::Clamp(Strength, 0.3f, 3.f);
	const float K = FMath::Max(Radius, 30.f) / 200.f;		// 2 m shock = 1x

	// shock ring of dust flat on the ground (ring texture radius ~ 0.39 of the card)
	FEmit E;
	E.Cell = Ring; E.Color = Style.Dust * 1.3f; E.At = At + Normal * 6.f; E.Normal = Normal; E.bFlat = true; E.RollSpeed = 0.f;
	E.Size = FVector2D(Radius * 0.75f, Radius * 0.75f); E.Grow = 3.4f; E.Life = FVector2D(0.45f, 0.45f);
	FX->Emit(E);

	// wall of dust rolling outward
	E = FEmit();
	E.Count = FMath::RoundToInt((10.f + 8.f * S) * Style.Count); E.Cell = HitFX::Dust; E.Color = Style.Dust; E.At = At + Normal * 10.f;
	E.Normal = Normal; E.bRadial = true; E.RingRadius = Radius * 0.35f; E.UpBias = 0.2f;
	E.Speed = FVector2D(250.f, 520.f) * FMath::Sqrt(K * S); E.Size = FVector2D(30.f, 55.f) * FMath::Pow(K, 0.7f) * Style.Size; E.Grow = 2.5f;
	E.Life = FVector2D(0.8f, 1.2f); E.Drag = 3.2f; E.Gravity = -20.f;
	FX->Emit(E);

	// rocks thrown up
	E = FEmit();
	E.Count = FMath::RoundToInt(8.f * S); E.Cell = Chip; E.Color = Surface == 4 ? FLinearColor(0.85f, 0.88f, 0.92f) : RockColor;
	E.At = At + Normal * 5.f; E.Extent = FVector(Radius * 0.3f, Radius * 0.3f, 5.f); E.Dir = Normal; E.Spread = 0.55f;
	E.Speed = FVector2D(350.f, 750.f) * FMath::Sqrt(S); E.Size = FVector2D(7.f, 15.f) * FMath::Sqrt(K); E.Life = FVector2D(0.8f, 1.1f);
	E.Gravity = 1100.f; E.Drag = 0.8f;
	FX->Emit(E);

	// the surface's own debris (leaves, snow, grass)
	if (Style.BitCell != NoBits && Style.BitCell != Chip)
	{
		E.Count = FMath::RoundToInt(6.f * S * Style.BitCount); E.Cell = Style.BitCell; E.Color = Style.BitColor;
		E.Gravity = Style.BitGravity; E.Drag = Style.BitDrag; E.Size = FVector2D(5.f, 9.f) * FMath::Sqrt(K);
		E.Stretch = Style.BitCell == Spark ? 0.025f : 0.f;
		FX->Emit(E);
	}
	else if (Surface == 1 || Surface == 5)
	{
		E.Count = FMath::RoundToInt(6.f * S * Style.BitCount); E.Cell = Chip; E.Color = Style.BitColor;
		E.Gravity = Style.BitGravity; E.Drag = Style.BitDrag; E.Size = FVector2D(4.f, 7.f) * FMath::Sqrt(K);
		FX->Emit(E);
	}
	FX->Build();

	UCombatFXComponent::ShakeNear(WorldContext, At, 1.2f * S, FMath::Max(Radius * 8.f, 1500.f), 0.35f);
	return FX;
}

// ---------------------------------------------------------------- heal / level up / bonfire

AHitEffect* AHitEffect::SpawnHeal(const UObject* WorldContext, AActor* Target)
{
	if (!Target)
	{
		return nullptr;
	}
	using namespace HitFX;
	const FBox Body = BodyBounds(Target);
	AHitEffect* FX = SpawnAt(WorldContext, Body.GetCenter());
	if (!FX)
	{
		return nullptr;
	}
	const FLinearColor Green(0.55f, 1.f, 0.4f);
	const FVector Ext = Body.GetExtent() * 0.9f;

	FEmit E;
	E.Count = 22; E.Cell = Glow; E.bGlow = true; E.Color = Green * 2.5f; E.At = Body.GetCenter(); E.Extent = Ext;
	E.Dir = FVector::UpVector; E.Spread = 0.25f; E.Speed = FVector2D(50.f, 120.f); E.Size = FVector2D(5.f, 9.f); E.Grow = 0.5f;
	E.Life = FVector2D(0.7f, 1.2f); E.MaxDelay = 0.5f; E.Gravity = -40.f;
	FX->Emit(E);
	E.Count = 6; E.Cell = Star; E.Color = FLinearColor(1.f, 0.95f, 0.6f) * 3.f; E.Speed = FVector2D(20.f, 40.f); E.Size = FVector2D(10.f, 16.f);
	E.Grow = 0.8f; E.Life = FVector2D(0.3f, 0.5f); E.MaxDelay = 0.6f;
	FX->Emit(E);
	E = FEmit();
	E.Cell = Ring; E.bGlow = true; E.Color = Green * 1.5f; E.At = FVector(Body.GetCenter().X, Body.GetCenter().Y, Body.Min.Z + 3.f);
	E.bFlat = true; E.RollSpeed = 0.f; E.Size = FVector2D(40.f, 40.f); E.Grow = 3.f; E.Life = FVector2D(0.6f, 0.6f);
	FX->Emit(E);

	FX->Build();
	FX->SetFollow(Target);
	FX->StartFlash(Target, FLinearColor(0.4f, 1.f, 0.35f), 0.5f, 0.7f);
	return FX;
}

AHitEffect* AHitEffect::SpawnLevelUp(const UObject* WorldContext, AActor* Target)
{
	if (!Target)
	{
		return nullptr;
	}
	using namespace HitFX;
	const FBox Body = BodyBounds(Target);
	const FVector Feet(Body.GetCenter().X, Body.GetCenter().Y, Body.Min.Z + 3.f);
	AHitEffect* FX = SpawnAt(WorldContext, Body.GetCenter());
	if (!FX)
	{
		return nullptr;
	}
	const FLinearColor Gold(1.f, 0.78f, 0.3f);

	FEmit E;
	E.Cell = Ring; E.bGlow = true; E.Color = Gold * 2.5f; E.At = Feet; E.bFlat = true; E.RollSpeed = 0.f;
	E.Size = FVector2D(50.f, 50.f); E.Grow = 5.f; E.Life = FVector2D(0.7f, 0.7f);
	FX->Emit(E);
	E.MaxDelay = 0.3f; E.Color = Gold * 1.5f; E.Grow = 3.5f;
	FX->Emit(E);

	// streaks of light rising from a circle around the feet
	E = FEmit();
	E.Count = 24; E.Cell = Spark; E.bGlow = true; E.Color = Gold * 4.f; E.At = Feet + FVector(0.f, 0.f, 5.f); E.RingRadius = 45.f;
	E.Dir = FVector::UpVector; E.Spread = 0.08f; E.Speed = FVector2D(350.f, 600.f); E.Size = FVector2D(4.f, 7.f); E.Grow = 0.7f;
	E.Stretch = 0.08f; E.Life = FVector2D(0.5f, 0.8f); E.Drag = 1.2f; E.Gravity = -100.f; E.MaxDelay = 0.45f;
	FX->Emit(E);

	E = FEmit();
	E.Count = 16; E.Cell = Glow; E.bGlow = true; E.Color = Gold * 2.5f; E.At = Body.GetCenter(); E.Extent = Body.GetExtent() * 0.8f;
	E.Dir = FVector::UpVector; E.Spread = 0.3f; E.Speed = FVector2D(40.f, 100.f); E.Size = FVector2D(6.f, 10.f); E.Grow = 0.5f;
	E.Life = FVector2D(1.f, 1.5f); E.Gravity = -40.f; E.MaxDelay = 0.4f;
	FX->Emit(E);

	E = FEmit();
	E.Cell = Star; E.bGlow = true; E.Color = Gold * 3.f; E.At = Body.GetCenter() + FVector(0.f, 0.f, Body.GetExtent().Z * 0.3f);
	E.Size = FVector2D(120.f, 120.f); E.Grow = 1.3f; E.Life = FVector2D(0.3f, 0.3f);
	FX->Emit(E);

	FX->Build();
	FX->SetFollow(Target);
	FX->StartFlash(Target, Gold, 0.7f, 0.8f);
	return FX;
}

AHitEffect* AHitEffect::SpawnBonfireEmbers(const UObject* WorldContext, const FVector& At)
{
	using namespace HitFX;
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	const FLinearColor Fire(1.f, 0.5f, 0.12f);

	FEmit E;
	E.Cell = Glow; E.bGlow = true; E.Color = FLinearColor(1.f, 0.55f, 0.2f) * 2.f; E.At = At; E.Size = FVector2D(160.f, 160.f); E.Grow = 1.4f;
	E.Life = FVector2D(0.6f, 0.6f);
	FX->Emit(E);

	E = FEmit();
	E.Count = 40; E.Cell = Spark; E.bGlow = true; E.Color = Fire * 5.f; E.At = At; E.Extent = FVector(25.f, 25.f, 20.f);
	E.Dir = FVector::UpVector; E.Spread = 0.35f; E.Speed = FVector2D(120.f, 320.f); E.Size = FVector2D(2.5f, 4.f); E.Grow = 0.5f;
	E.Stretch = 0.03f; E.Life = FVector2D(1.f, 2.f); E.Drag = 1.f; E.Gravity = -60.f; E.MaxDelay = 1.2f;
	FX->Emit(E);

	FX->Build();
	return FX;
}

// ---------------------------------------------------------------- last boss: paint

AHitEffect* AHitEffect::SpawnPaintGather(const UObject* WorldContext, USceneComponent* Comp, FName Socket, float Duration)
{
	if (!Comp)
	{
		return nullptr;
	}
	using namespace HitFX;
	const FVector At = Socket.IsNone() ? Comp->GetComponentLocation() : Comp->GetSocketLocation(Socket);
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	const float D = FMath::Max(Duration, 0.3f);

	// paint drops and coloured sparks flying in from all around
	FEmit E;
	E.Count = 26; E.Cell = Droplet; E.bPalette = true; E.Color = FLinearColor(1.f, 1.f, 1.f); E.At = At; E.InwardRadius = 150.f;
	E.Size = FVector2D(5.f, 9.f); E.Grow = 0.5f; E.Life = FVector2D(0.35f, 0.55f); E.MaxDelay = FMath::Max(D - 0.55f, 0.f);
	FX->Emit(E);
	E.Count = 14; E.Cell = Glow; E.bGlow = true; E.Color = FLinearColor(3.f, 3.f, 3.f); E.InwardRadius = 110.f; E.Size = FVector2D(6.f, 10.f);
	E.Life = FVector2D(0.3f, 0.5f);
	FX->Emit(E);

	// the hand glows brighter and brighter until the release
	E = FEmit();
	E.Cell = Glow; E.bGlow = true; E.Color = FLinearColor(1.f, 0.95f, 0.9f) * 2.5f; E.At = At; E.Size = FVector2D(40.f, 40.f); E.Grow = 2.5f;
	E.Life = FVector2D(D, D); E.bBuildUp = true;
	FX->Emit(E);

	FX->Build();
	FX->SetFollow(Comp, Socket);
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintBurst(const UObject* WorldContext, const FVector& At, const FVector& InDir, float Scale)
{
	using namespace HitFX;
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	const float S = FMath::Max(Scale, 0.2f);
	const FVector Dir = InDir.IsNearlyZero() ? FVector::UpVector : InDir.GetSafeNormal();

	FEmit E;
	E.Cell = Star; E.bGlow = true; E.Color = FLinearColor(4.f, 4.f, 4.f); E.At = At; E.Size = FVector2D(110.f, 110.f) * S; E.Grow = 1.3f;
	E.Life = FVector2D(0.15f, 0.15f);
	FX->Emit(E);
	E.Cell = Ring; E.Color = FLinearColor(2.f, 2.f, 2.f); E.Size = FVector2D(30.f, 30.f) * S; E.Grow = 4.f; E.Life = FVector2D(0.25f, 0.25f);
	FX->Emit(E);

	// flying drops and splats of every colour
	E = FEmit();
	E.Count = FMath::RoundToInt(22 * S); E.Cell = Tear; E.bPalette = true; E.At = At; E.Dir = Dir; E.Spread = 0.55f;
	E.Speed = FVector2D(500.f, 1000.f) * S; E.Size = FVector2D(5.f, 9.f) * S; E.Stretch = 0.03f; E.Gravity = 700.f; E.Drag = 1.5f;
	E.Life = FVector2D(0.5f, 0.8f);
	FX->Emit(E);
	E.Count = FMath::RoundToInt(8 * S); E.Cell = Splat; E.Spread = 0.7f; E.Speed = FVector2D(200.f, 450.f) * S; E.Size = FVector2D(18.f, 30.f) * S;
	E.Stretch = 0.f; E.Grow = 1.4f; E.Life = FVector2D(0.4f, 0.6f); E.Gravity = 300.f; E.Drag = 3.f; E.RollSpeed = 1.f;
	FX->Emit(E);

	FX->Build();
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintForm(const UObject* WorldContext, const FVector& A, const FVector& B, float Duration)
{
	using namespace HitFX;
	AHitEffect* FX = SpawnAt(WorldContext, (A + B) * 0.5f);
	if (!FX)
	{
		return nullptr;
	}
	const float D = FMath::Clamp(Duration, 0.15f, 1.f);
	const int32 K = FMath::Clamp(FMath::RoundToInt(FVector::Dist(A, B) / 60.f), 3, 10);
	for (int32 i = 0; i < K; ++i)
	{
		const FVector P = FMath::Lerp(A, B, (i + 0.5f) / K);
		FEmit E;
		E.Count = 2; E.Cell = Droplet; E.bPalette = true; E.At = P; E.InwardRadius = 90.f; E.Size = FVector2D(5.f, 8.f); E.Grow = 0.6f;
		E.Life = FVector2D(D * 0.6f, D);
		FX->Emit(E);
		E.Count = 1; E.Cell = Star; E.bGlow = true; E.Color = FLinearColor(2.f, 2.f, 2.f); E.InwardRadius = 0.f; E.Extent = FVector(10.f);
		E.Size = FVector2D(12.f, 20.f); E.Grow = 1.2f; E.Life = FVector2D(0.25f, 0.3f); E.MaxDelay = D;
		FX->Emit(E);
	}
	FX->Build();
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintDrip(const UObject* WorldContext, const FVector& A, const FVector& B)
{
	using namespace HitFX;
	AHitEffect* FX = SpawnAt(WorldContext, (A + B) * 0.5f);
	if (!FX)
	{
		return nullptr;
	}
	const int32 K = FMath::Clamp(FMath::RoundToInt(FVector::Dist(A, B) / 50.f), 3, 12);
	for (int32 i = 0; i < K; ++i)
	{
		const FVector P = FMath::Lerp(A, B, (i + 0.5f) / K);
		FEmit E;
		E.Count = 2; E.Cell = Tear; E.bPalette = true; E.At = P; E.Extent = FVector(8.f); E.Dir = -FVector::UpVector; E.Spread = 0.3f;
		E.Speed = FVector2D(50.f, 150.f); E.Size = FVector2D(4.f, 7.f); E.Stretch = 0.03f; E.Gravity = 900.f; E.Life = FVector2D(0.5f, 0.8f);
		E.MaxDelay = 0.15f;
		FX->Emit(E);
		E.Count = 1; E.Cell = Splat; E.Spread = 1.f; E.Speed = FVector2D(40.f, 100.f); E.Size = FVector2D(12.f, 20.f); E.Stretch = 0.f;
		E.Grow = 1.2f; E.Gravity = 200.f; E.Drag = 2.f; E.Life = FVector2D(0.4f, 0.6f); E.RollSpeed = 1.5f;
		FX->Emit(E);
	}
	FX->Build();
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintImpact(const UObject* WorldContext, const FVector& InAt, float Radius, const AActor* Ignore)
{
	using namespace HitFX;
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	FVector At, Normal;
	uint8 Surface;
	HitFX::Ground(World, InAt, Ignore, At, Normal, Surface);
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	const float R = FMath::Max(Radius, 40.f);

	// light ring on the ground
	FEmit E;
	E.Cell = Ring; E.bGlow = true; E.Color = FLinearColor(1.5f, 1.5f, 1.5f); E.At = At + Normal * 5.f; E.Normal = Normal; E.bFlat = true;
	E.RollSpeed = 0.f; E.Size = FVector2D(R * 0.75f, R * 0.75f); E.Grow = 3.4f; E.Life = FVector2D(0.4f, 0.4f);
	FX->Emit(E);

	// paint splats left lying on the ground (a big one in the middle)
	E = FEmit();
	E.Cell = Splat; E.bPalette = true; E.At = At + Normal * 7.f; E.Normal = Normal; E.bFlat = true; E.RollSpeed = 0.f;
	E.Size = FVector2D(R * 0.9f, R * 1.1f); E.Grow = 1.1f; E.Life = FVector2D(1.8f, 2.2f); E.Extent = FVector::ZeroVector;
	FX->Emit(E);
	E.Count = 6; E.At = At + Normal * 6.f; E.RingRadius = R * 0.45f; E.Size = FVector2D(R * 0.3f, R * 0.55f); E.Life = FVector2D(1.4f, 2.f);
	FX->Emit(E);

	// drops thrown up
	E = FEmit();
	E.Count = 16; E.Cell = Tear; E.bPalette = true; E.At = At + Normal * 10.f; E.Extent = FVector(R * 0.3f, R * 0.3f, 5.f); E.Dir = Normal;
	E.Spread = 0.6f; E.Speed = FVector2D(400.f, 800.f); E.Size = FVector2D(5.f, 9.f); E.Stretch = 0.03f; E.Gravity = 1100.f; E.Drag = 0.5f;
	E.Life = FVector2D(0.6f, 0.9f);
	FX->Emit(E);

	// a little ground dust
	E = FEmit();
	E.Count = 8; E.Cell = HitFX::Dust; E.Color = StyleFor(Surface).Dust; E.At = At + Normal * 10.f; E.Normal = Normal; E.bRadial = true;
	E.RingRadius = R * 0.4f; E.UpBias = 0.2f; E.Speed = FVector2D(200.f, 400.f); E.Size = FVector2D(25.f, 45.f); E.Grow = 2.3f;
	E.Life = FVector2D(0.6f, 0.9f); E.Drag = 3.2f;
	FX->Emit(E);

	FX->Build();
	UCombatFXComponent::ShakeNear(WorldContext, At, 1.f, FMath::Max(R * 8.f, 1500.f), 0.3f);
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintSplash(const UObject* WorldContext, const FVector& At, const FVector& InNormal)
{
	using namespace HitFX;
	AHitEffect* FX = SpawnAt(WorldContext, At);
	if (!FX)
	{
		return nullptr;
	}
	const FVector N = InNormal.IsNearlyZero() ? FVector::UpVector : InNormal.GetSafeNormal();
	FEmit E;
	E.Count = 8; E.Cell = Tear; E.bPalette = true; E.At = At + N * 5.f; E.Dir = N; E.Spread = 0.7f; E.Speed = FVector2D(200.f, 450.f);
	E.Size = FVector2D(3.f, 6.f); E.Stretch = 0.03f; E.Gravity = 900.f; E.Life = FVector2D(0.4f, 0.6f);
	FX->Emit(E);
	E = FEmit();
	E.Cell = Splat; E.bPalette = true; E.At = At + N * 6.f; E.Normal = N; E.bFlat = true; E.RollSpeed = 0.f; E.Extent = FVector::ZeroVector;
	E.Size = FVector2D(40.f, 60.f); E.Grow = 1.1f; E.Life = FVector2D(1.2f, 1.6f);
	FX->Emit(E);
	FX->Build();
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintAura(const UObject* WorldContext, AActor* Boss)
{
	if (!Boss)
	{
		return nullptr;
	}
	using namespace HitFX;
	const FBox Body = BodyBounds(Boss);
	AHitEffect* FX = SpawnAt(WorldContext, Body.GetCenter());
	if (!FX)
	{
		return nullptr;
	}
	FEmit E;
	E.Count = 3; E.Cell = Glow; E.bGlow = true; E.bPalette = true; E.Color = FLinearColor(2.5f, 2.5f, 2.5f); E.At = Body.GetCenter();
	E.Extent = Body.GetExtent() * FVector(1.1f, 1.1f, 0.8f); E.Dir = FVector::UpVector; E.Spread = 0.4f; E.Speed = FVector2D(30.f, 80.f);
	E.Size = FVector2D(6.f, 12.f); E.Grow = 0.6f; E.Life = FVector2D(1.5f, 2.5f); E.Gravity = -30.f; E.Drag = 0.5f; E.MaxDelay = 0.25f;
	FX->Emit(E);
	E.Count = 1; E.Cell = Daub; E.bGlow = false; E.Color = FLinearColor::White; E.Size = FVector2D(14.f, 22.f); E.Grow = 0.8f;
	E.Life = FVector2D(1.5f, 2.f); E.RollSpeed = 0.8f;
	FX->Emit(E);
	FX->Build();
	FX->SetFollow(Boss);
	return FX;
}

AHitEffect* AHitEffect::SpawnPaintDissolve(const UObject* WorldContext, AActor* Boss)
{
	if (!Boss)
	{
		return nullptr;
	}
	using namespace HitFX;
	const FBox Body = BodyBounds(Boss);
	const FVector C = Body.GetCenter();
	const FVector Ext = Body.GetExtent();
	AHitEffect* FX = SpawnAt(WorldContext, C);
	if (!FX)
	{
		return nullptr;
	}

	FEmit E;
	E.Cell = Star; E.bGlow = true; E.Color = FLinearColor(4.f, 4.f, 4.f); E.At = C; E.Size = FVector2D(Ext.Z * 2.f, Ext.Z * 2.f); E.Grow = 1.3f;
	E.Life = FVector2D(0.3f, 0.3f);
	FX->Emit(E);

	// the body comes apart into floating splats and brush daubs, rising
	E = FEmit();
	E.Count = 30; E.Cell = Splat; E.bPalette = true; E.At = C; E.Extent = Ext * 0.8f; E.Dir = FVector::UpVector; E.Spread = 0.9f;
	E.Speed = FVector2D(80.f, 260.f); E.Size = FVector2D(20.f, 45.f); E.Grow = 1.6f; E.Life = FVector2D(1.f, 1.6f); E.MaxDelay = 0.5f;
	E.Gravity = -40.f; E.Drag = 1.5f; E.RollSpeed = 1.f;
	FX->Emit(E);
	E.Count = 16; E.Cell = Daub;
	FX->Emit(E);

	// drops falling
	E = FEmit();
	E.Count = 30; E.Cell = Tear; E.bPalette = true; E.At = C; E.Extent = Ext * 0.8f; E.Dir = -FVector::UpVector; E.Spread = 0.5f;
	E.Speed = FVector2D(50.f, 200.f); E.Size = FVector2D(5.f, 9.f); E.Stretch = 0.03f; E.Gravity = 900.f; E.Life = FVector2D(0.6f, 1.f);
	E.MaxDelay = 0.6f;
	FX->Emit(E);

	// coloured light motes
	E = FEmit();
	E.Count = 24; E.Cell = Glow; E.bGlow = true; E.bPalette = true; E.Color = FLinearColor(3.f, 3.f, 3.f); E.At = C; E.Extent = Ext * 0.8f;
	E.Dir = FVector::UpVector; E.Spread = 0.5f; E.Speed = FVector2D(60.f, 180.f); E.Size = FVector2D(8.f, 14.f); E.Grow = 0.5f;
	E.Life = FVector2D(1.2f, 2.f); E.Gravity = -50.f; E.MaxDelay = 0.5f;
	FX->Emit(E);

	// paint pooled on the ground
	FVector Floor, Normal;
	uint8 Surface;
	HitFX::Ground(FX->GetWorld(), FVector(C.X, C.Y, Body.Min.Z + 20.f), Boss, Floor, Normal, Surface);
	E = FEmit();
	E.Count = 6; E.Cell = Splat; E.bPalette = true; E.At = Floor + Normal * 6.f; E.Normal = Normal; E.bFlat = true; E.RollSpeed = 0.f;
	E.RingRadius = FMath::Max(Ext.X, Ext.Y) * 0.6f; E.Size = FVector2D(50.f, 90.f); E.Grow = 1.15f; E.Life = FVector2D(2.f, 3.f);
	E.MaxDelay = 0.4f;
	FX->Emit(E);

	FX->Build();
	return FX;
}

// ---------------------------------------------------------------- cards

void AHitEffect::Emit(const FEmit& E)
{
	const FVector N = E.Normal.IsNearlyZero() ? FVector::UpVector : E.Normal.GetSafeNormal();
	const FVector T1 = FVector::CrossProduct(N, FMath::Abs(N.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
	const FVector T2 = FVector::CrossProduct(N, T1);
	const bool bTumble = !(E.Cell == HitFX::Star || E.Cell == HitFX::Ring || E.Cell == HitFX::Glow);

	for (int32 i = 0; i < E.Count; ++i)
	{
		FBit B;
		// position: box, or a circle in the plane of Normal
		FVector Out = FVector::ZeroVector;
		B.Position = E.At + FVector(FMath::FRandRange(-1.f, 1.f) * E.Extent.X, FMath::FRandRange(-1.f, 1.f) * E.Extent.Y, FMath::FRandRange(-1.f, 1.f) * E.Extent.Z);
		if (E.RingRadius > 0.f)
		{
			const float A = FMath::FRandRange(0.f, 2.f * PI);
			Out = T1 * FMath::Cos(A) + T2 * FMath::Sin(A);
			B.Position = E.At + Out * E.RingRadius * FMath::FRandRange(0.85f, 1.15f);
		}

		// direction
		FVector D;
		if (E.bRadial)
		{
			if (Out.IsZero())
			{
				const float A = FMath::FRandRange(0.f, 2.f * PI);
				Out = T1 * FMath::Cos(A) + T2 * FMath::Sin(A);
			}
			D = (Out + N * E.UpBias * FMath::FRandRange(0.5f, 1.5f)).GetSafeNormal();
		}
		else
		{
			D = (E.Dir.GetSafeNormal() * (1.f - E.Spread) + FMath::VRand() * E.Spread).GetSafeNormal();
			if (D.IsNearlyZero())
			{
				D = E.Dir.GetSafeNormal();
			}
		}
		B.Velocity = D * FMath::FRandRange(E.Speed.X, E.Speed.Y);
		B.Normal = N;
		B.StartSize = FMath::FRandRange(E.Size.X, E.Size.Y);
		B.EndSize = B.StartSize * E.Grow;
		B.Life = FMath::Max(FMath::FRandRange(E.Life.X, E.Life.Y), 0.02f);
		if (E.InwardRadius > 0.f)
		{
			// from a sphere around At straight in, arriving as it dies
			const FVector From = E.At + FMath::VRand() * E.InwardRadius * FMath::FRandRange(0.7f, 1.f);
			B.Velocity = (E.At - From) / B.Life;
			B.Position = From;
		}
		B.Delay = FMath::FRandRange(0.f, E.MaxDelay);
		B.Roll = FMath::FRandRange(0.f, 2.f * PI);
		B.RollSpeed = E.RollSpeed >= 0.f ? E.RollSpeed * (FMath::RandBool() ? 1.f : -1.f)
			: (bTumble ? FMath::FRandRange(-9.f, 9.f) : FMath::FRandRange(-0.6f, 0.6f));
		B.Gravity = E.Gravity;
		B.Drag = E.Drag;
		B.Stretch = E.Stretch;
		B.Color = E.bPalette ? HitFX::RandomPaint() * E.Color.R : E.Color;
		B.Cell = E.Cell;
		B.bGlow = E.bGlow;
		B.bFlat = E.bFlat;
		B.bBuildUp = E.bBuildUp;
		B.Instance = INDEX_NONE;
		BitData.Add(B);
	}
}

void AHitEffect::SetFollow(AActor* Actor)
{
	Follow = Actor;
	FollowComp = nullptr;
	FollowLast = GetFollowLocation();
}

void AHitEffect::SetFollow(USceneComponent* Comp, FName Socket)
{
	Follow = nullptr;
	FollowComp = Comp;
	FollowSocket = Socket;
	FollowLast = GetFollowLocation();
}

FVector AHitEffect::GetFollowLocation() const
{
	if (FollowComp.IsValid())
	{
		return FollowSocket.IsNone() ? FollowComp->GetComponentLocation() : FollowComp->GetSocketLocation(FollowSocket);
	}
	return Follow.IsValid() ? Follow->GetActorLocation() : FollowLast;
}

void AHitEffect::Build()
{
	int32 NumGlow = 0, NumBits = 0;
	TArray<FTransform> GlowXf, BitXf;
	for (FBit& B : BitData)
	{
		B.Instance = B.bGlow ? NumGlow++ : NumBits++;
		(B.bGlow ? GlowXf : BitXf).Add(FTransform(FQuat::Identity, B.Position, FVector(0.001f)));
	}
	Glows->AddInstances(GlowXf, false, true);
	Bits->AddInstances(BitXf, false, true);
	for (const FBit& B : BitData)
	{
		const float Data[5] = { float(B.Cell), 0.f, B.Color.R, B.Color.G, B.Color.B };
		(B.bGlow ? Glows : Bits)->SetCustomData(B.Instance, TArrayView<const float>(Data, 5), false);
	}

	if (NumGlow > 0)
	{
		if (UMaterialInstanceDynamic* MID = Glows->CreateDynamicMaterialInstance(0))
		{
			MID->SetScalarParameterValue(TEXT("Brightness"), GetUnlitBrightness(this));
		}
	}
	Glows->SetVisibility(NumGlow > 0);
	Bits->SetVisibility(NumBits > 0);
	Glows->MarkRenderStateDirty();
	Bits->MarkRenderStateDirty();
}

void AHitEffect::StartFlash(AActor* Victim, const FLinearColor& Color, float Strength, float Duration)
{
	if (!FlashMaterial || !Victim)
	{
		return;
	}
	FlashMID = UMaterialInstanceDynamic::Create(FlashMaterial, this);
	FlashMID->SetVectorParameterValue(TEXT("Color"), Color);
	FlashMID->SetScalarParameterValue(TEXT("Brightness"), GetUnlitBrightness(this));
	FlashMID->SetScalarParameterValue(TEXT("Flash"), Strength);
	FlashStrength = Strength;
	FlashDuration = Duration;

	// the visible body (same filter as the death smoke)
	TInlineComponentArray<UMeshComponent*> Meshes(Victim);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->bHiddenInGame || Mesh->IsA<UInstancedStaticMeshComponent>())
		{
			continue;
		}
		if (!Mesh->IsA<UStaticMeshComponent>() && !Mesh->IsA<USkeletalMeshComponent>())
		{
			continue;
		}
		const FString Name = Mesh->GetName();
		if (Name.StartsWith(TEXT("HealthBar")) || Name.StartsWith(TEXT("LockOn")) || Name.StartsWith(TEXT("FogPuff")))
		{
			continue;
		}
		// never replace someone else's overlay; an older flash is fine to take over
		UMaterialInterface* Current = Mesh->GetOverlayMaterial();
		if (Current && Current->GetBaseMaterial() != FlashMaterial->GetBaseMaterial())
		{
			continue;
		}
		Mesh->SetOverlayMaterial(FlashMID);
		FlashMeshes.Add(Mesh);
	}
}

void AHitEffect::EndFlash()
{
	for (const TWeakObjectPtr<UMeshComponent>& Mesh : FlashMeshes)
	{
		if (Mesh.IsValid() && FlashMID && Mesh->GetOverlayMaterial() == FlashMID)
		{
			Mesh->SetOverlayMaterial(nullptr);
		}
	}
	FlashMeshes.Reset();
	FlashDuration = 0.f;
}

void AHitEffect::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndFlash();
	Super::EndPlay(EndPlayReason);
}

void AHitEffect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	bool bAlive = false;

	// victim flash: quick fade
	if (FlashMeshes.Num() > 0)
	{
		const float T = Age / FMath::Max(FlashDuration, 0.01f);
		if (T >= 1.f)
		{
			EndFlash();
		}
		else
		{
			FlashMID->SetScalarParameterValue(TEXT("Flash"), FlashStrength * FMath::Square(1.f - T));
			bAlive = true;
		}
	}

	// carried along with a moving target
	FVector FollowDelta = FVector::ZeroVector;
	if (Follow.IsValid() || FollowComp.IsValid())
	{
		const FVector Now = GetFollowLocation();
		FollowDelta = Now - FollowLast;
		FollowLast = Now;
	}

	FVector CamLoc = GetActorLocation() + FVector(-1000.f, 0.f, 0.f);
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = Cam->GetCameraLocation();
	}

	TArray<FTransform> GlowXf, BitXf;
	GlowXf.SetNum(Glows->GetInstanceCount());
	BitXf.SetNum(Bits->GetInstanceCount());
	for (FBit& B : BitData)
	{
		const float Local = Age - B.Delay;
		const float T = FMath::Clamp(Local / B.Life, 0.f, 1.f);
		if (Local < B.Life)
		{
			bAlive = true;
		}
		B.Position += FollowDelta;
		if (Local > 0.f)
		{
			B.Velocity *= FMath::Exp(-B.Drag * DeltaSeconds);
			B.Velocity.Z -= B.Gravity * DeltaSeconds;
			B.Position += B.Velocity * DeltaSeconds;
			B.Roll += B.RollSpeed * DeltaSeconds;
		}

		const FVector ToCam = (CamLoc - B.Position).GetSafeNormal();
		const float Grow = 1.f - FMath::Pow(1.f - T, 2.5f);
		const float Size = FMath::Lerp(B.StartSize, B.EndSize, Grow);
		FTransform Xf;
		if (Local <= 0.f || T >= 1.f)
		{
			Xf = FTransform(FQuat::Identity, B.Position, FVector(0.001f));
		}
		else if (B.Stretch > 0.f)
		{
			// a streak along the velocity, seen side-on
			FVector Along = B.Velocity - ToCam * FVector::DotProduct(B.Velocity, ToCam);
			if (Along.IsNearlyZero())
			{
				Along = B.Velocity.IsNearlyZero() ? FVector::UpVector : B.Velocity;
			}
			const float Length = FMath::Max(B.Velocity.Size() * B.Stretch, Size * 2.f);
			Xf = FTransform(FRotationMatrix::MakeFromZX(ToCam, Along).ToQuat(), B.Position, FVector(Length / 100.f, Size / 100.f, 1.f));
		}
		else
		{
			const FVector Face = B.bFlat ? B.Normal : ToCam;
			const FQuat Facing = FRotationMatrix::MakeFromZ(Face).ToQuat() * FQuat(FVector::UpVector, B.Roll);
			Xf = FTransform(Facing, B.Position, FVector(Size / 100.f));
		}
		(B.bGlow ? GlowXf : BitXf)[B.Instance] = Xf;

		// glows flash in and fade from early on, bits stay solid and fade at the end
		const float FadeIn = FMath::Clamp(T / (B.bGlow ? 0.04f : 0.08f), 0.f, 1.f);
		const float FadeOut = B.bGlow ? FMath::Pow(1.f - T, 1.5f) : 1.f - FMath::SmoothStep(0.55f, 1.f, T);
		const float Opacity = B.bBuildUp ? FMath::Clamp(T * T * 1.2f, 0.f, 1.f) * (T < 1.f ? 1.f : 0.f) : FadeIn * FadeOut;
		(B.bGlow ? Glows : Bits)->SetCustomDataValue(B.Instance, 1, Opacity, false);
	}
	if (GlowXf.Num() > 0)
	{
		Glows->BatchUpdateInstancesTransforms(0, GlowXf, true, true, false);
	}
	if (BitXf.Num() > 0)
	{
		Bits->BatchUpdateInstancesTransforms(0, BitXf, true, true, false);
	}

	if (!bAlive)
	{
		Destroy();
	}
}
