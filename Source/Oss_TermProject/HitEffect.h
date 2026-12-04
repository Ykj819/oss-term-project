// Short particle effects made of cards on two instanced engine planes (like ADeathSmoke), all from one atlas T_HitFX
// (Export/Blender/scripts/textures/gen_hit_fx.py, Tools/import_hit_effects.py -> /Game/Effects/Hit):
//   Glows (M_HitFX_Add, unlit additive): star flash, sparks (stretched along their velocity), ring, soft glow
//   Bits  (M_HitFX_Bits, lit translucent): dust, wood chips / leaves, cotton fluff, cloth scraps
// Per instance custom data: 0 = atlas cell, 1 = opacity, 2..4 = colour. Cards face the camera, or lie flat on the ground.
//  - Spawn(): combat impacts; Victim (optional) flashes (overlay material M_HitFlash) and plush enemies spill stuffing
//  - SpawnSurfaceDust(): footstep / roll / landing dust coloured by the ground's surface type (DefaultEngine.ini)
//  - SpawnGroundImpact(): boss slams (shock ring on the ground, dust wall, rock bits, camera shake near the player)
//  - SpawnHeal() / SpawnLevelUp() / SpawnBonfireEmbers()

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HitEffect.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMeshComponent;

UENUM(BlueprintType)
enum class EHitFX : uint8
{
	EnemyHitWood,		// wooden weapon lands
	EnemyHitIron,		// metal weapon lands
	EnemyHitFist,
	PlayerHurt,			// the player takes damage
	BlockWood,			// player guard, wooden weapon / no weapon
	BlockIron,			// player guard, metal weapon
	PerfectBlock,
	GuardBreak,
	Deflect				// player's hit bounces off a shield
};

UENUM(BlueprintType)
enum class EDustKind : uint8
{
	Step,		// running footstep
	Roll,		// roll contact (hands, back, feet)
	Land		// landing from a fall
};

UCLASS()
class AHitEffect : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	UInstancedStaticMeshComponent* Glows;

	UPROPERTY(VisibleAnywhere, Category="Components", meta = (AllowPrivateAccess = "true"))
	UInstancedStaticMeshComponent* Bits;

public:

	AHitEffect();

	/** Combat impact at At. Dir = direction the hit travels (sparks fly mostly along it).
	 *  Victim: flashes (enemy hits white, player red) and plush enemies (AEnemyCharacter) spill fluff + cloth. */
	static AHitEffect* Spawn(const UObject* WorldContext, EHitFX Type, const FVector& At, const FVector& Dir, float Scale = 1.f, AActor* Victim = nullptr);

	/** Dust on the ground at At (Surface = EPhysicalSurface index). Dir = the mover's direction (dust is kicked back) */
	static AHitEffect* SpawnSurfaceDust(const UObject* WorldContext, const FVector& At, const FVector& Normal, uint8 Surface, EDustKind Kind,
		const FVector& Dir, float Strength = 1.f);

	/** Something heavy hits the ground near At (found by a trace): shock ring of Radius, dust, rocks, camera shake */
	static AHitEffect* SpawnGroundImpact(const UObject* WorldContext, const FVector& At, float Radius, float Strength = 1.f, const AActor* Ignore = nullptr);

	/** Potion: green-gold motes rise around Target (follows it), the body glows softly */
	static AHitEffect* SpawnHeal(const UObject* WorldContext, AActor* Target);

	/** Level up: golden ring at the feet, rising light streaks, the body glows */
	static AHitEffect* SpawnLevelUp(const UObject* WorldContext, AActor* Target);

	/** Resting at a bonfire: a puff of light and a swirl of embers rising from the fire at At */
	static AHitEffect* SpawnBonfireEmbers(const UObject* WorldContext, const FVector& At);

	// ---- last boss (painter): multi-coloured paint

	/** Paint droplets gather into the socket over Duration (they follow it), glowing more and more; then PaintBurst */
	static AHitEffect* SpawnPaintGather(const UObject* WorldContext, USceneComponent* Comp, FName Socket, float Duration);

	/** Paint bursting out of At (mostly along Dir), with a flash */
	static AHitEffect* SpawnPaintBurst(const UObject* WorldContext, const FVector& At, const FVector& Dir, float Scale = 1.f);

	/** A weapon forming along A -> B: paint drops converge onto it over Duration, sparkles */
	static AHitEffect* SpawnPaintForm(const UObject* WorldContext, const FVector& A, const FVector& B, float Duration);

	/** A weapon dissolving along A -> B: it melts into dripping, falling paint */
	static AHitEffect* SpawnPaintDrip(const UObject* WorldContext, const FVector& A, const FVector& B);

	/** A summoned weapon hits the ground near At: ring, paint splats lying on the ground, drops thrown up, shake */
	static AHitEffect* SpawnPaintImpact(const UObject* WorldContext, const FVector& At, float Radius, const AActor* Ignore = nullptr);

	/** Small splash where an arrow sticks. Normal = surface normal */
	static AHitEffect* SpawnPaintSplash(const UObject* WorldContext, const FVector& At, const FVector& Normal);

	/** A few paint motes drifting up around Boss (call repeatedly; they follow it) */
	static AHitEffect* SpawnPaintAura(const UObject* WorldContext, AActor* Boss);

	/** Death: the body comes apart into paint (call before hiding the body) */
	static AHitEffect* SpawnPaintDissolve(const UObject* WorldContext, AActor* Boss);

	/** Unlit colour 1 looks dark grey under the project's physical auto exposure: brightness of a white sunlit surface */
	static float GetUnlitBrightness(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** One burst of cards */
	struct FEmit
	{
		int32 Count = 1;
		uint8 Cell = 0;
		bool bGlow = false;
		FLinearColor Color = FLinearColor::White;
		FVector At = FVector::ZeroVector;
		/** spawn box half size (world) */
		FVector Extent = FVector(3.f);
		/** > 0: spawn on a horizontal circle of this radius around At (plane of Normal), moving outward */
		float RingRadius = 0.f;
		/** Direction of travel; Spread 0 = exactly along Dir, 1 = any direction */
		FVector Dir = FVector::UpVector;
		float Spread = 1.f;
		/** Radial: random directions in the plane of Normal plus Normal * UpBias */
		bool bRadial = false;
		float UpBias = 0.f;
		FVector Normal = FVector::UpVector;
		FVector2D Speed = FVector2D::ZeroVector;
		FVector2D Size = FVector2D(10.f, 10.f);
		float Grow = 1.f;
		FVector2D Life = FVector2D(0.3f, 0.3f);
		float Gravity = 0.f;
		float Drag = 0.f;
		/** > 0: card stretched along the velocity (length = speed * Stretch, Size = width) */
		float Stretch = 0.f;
		float MaxDelay = 0.f;
		/** Card lies in the plane of Normal instead of facing the camera */
		bool bFlat = false;
		/** < 0: chosen from the cell (slow for glows, tumbling for bits) */
		float RollSpeed = -1.f;
		/** Each card takes a random paint colour (times Color's red channel as brightness) instead of Color */
		bool bPalette = false;
		/** > 0: start on a sphere of this radius around At and fly in, arriving at At when the card dies (Speed ignored) */
		float InwardRadius = 0.f;
		/** Opacity grows to the end instead of fading (gathering energy) */
		bool bBuildUp = false;
	};

	struct FBit
	{
		FVector Position;
		FVector Velocity;
		FVector Normal;
		FLinearColor Color;
		float StartSize;
		float EndSize;
		float Life;
		float Delay;
		float Roll;
		float RollSpeed;
		float Gravity;
		float Drag;
		float Stretch;
		uint8 Cell;
		bool bGlow;
		bool bFlat;
		bool bBuildUp;
		int32 Instance;
	};
	TArray<FBit> BitData;
	float Age = 0.f;

	/** cards move along with this actor (heal / level up) */
	TWeakObjectPtr<AActor> Follow;
	TWeakObjectPtr<USceneComponent> FollowComp;
	FName FollowSocket;
	FVector FollowLast = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> FlashMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlashMID;

	TArray<TWeakObjectPtr<UMeshComponent>> FlashMeshes;
	float FlashDuration = 0.f;
	float FlashStrength = 0.f;

	static AHitEffect* SpawnAt(const UObject* WorldContext, const FVector& At);
	void Emit(const FEmit& E);
	void SetFollow(AActor* Actor);
	void SetFollow(USceneComponent* Comp, FName Socket);
	FVector GetFollowLocation() const;
	void StartFlash(AActor* Victim, const FLinearColor& Color, float Strength, float Duration);
	void EndFlash();
	void Build();
};
