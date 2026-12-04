// A giant weapon summoned by the last boss (ALastBoss). It fades in with a puff of smoke, telegraphs, strikes once and
// fades out (dither "Fade" of M_SummonWeapon). Moves:
//   SwordSweep  - a sword lying flat beside the boss, pulled back, then swept horizontally through a wide fan in front
//   SwordRain   - a sword hovering high above a point, glowing ring on the ground, then dropping and sticking in
//   SpearThrust - a spear beside the boss aims at the player (ground line shows the path), pulls back, thrusts straight
//   AxeChop     - an axe above the player (follows them, ring on the ground), raised, then chopped down onto the ring
//   Arrow       - an arrow flies out from the boss's hand (up / left / right), stops, turns to the player and dashes
// Hits the player at most once (rolls dodge, blocks work from the weapon's side). No collision with the world except the
// arrows, which stick where they land. Meshes: /Game/Characters/LastBoss/Weapons (Tools/import_summon_weapons.py);
// every mesh points along +Z with its edge along X.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SummonedWeapon.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class ESummonMove : uint8
{
	SwordSweep,
	SwordRain,
	SpearThrust,
	AxeChop,
	Arrow
};

/** What to summon and where (all world space) */
struct FSummonSpec
{
	ESummonMove Move = ESummonMove::SwordRain;

	/** SwordSweep: pivot (grip, at sweep height). SwordRain / AxeChop: point on the ground to strike.
	 *  SpearThrust / Arrow: where the weapon appears */
	FVector Origin = FVector::ZeroVector;

	/** SwordSweep: boss forward. SpearThrust: first aim. AxeChop: chop direction (horizontal). Arrow: launch direction */
	FVector Direction = FVector::ForwardVector;

	/** Extra wait before striking (staggers a volley) */
	float Delay = 0.f;

	float Damage = 20.f;

	/** Mesh size multiplier */
	float Scale = 1.f;

	/** Time scale (phase 2 > 1 = faster) */
	float Speed = 1.f;

	/** SwordSweep: true = from the boss's left to its right */
	bool bMirror = false;
};

UCLASS()
class ASummonedWeapon : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Ground marker (engine plane with M_SummonWarning), world-absolute */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Warning;

	/** Brush-stroke (paint colour) / light-streak (arrows) trail while striking */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UMotionTrailComponent> Trail;

public:

	ASummonedWeapon();

	/** Spawns and starts a weapon. Owner = the boss (damage instigator), Target = the player */
	static ASummonedWeapon* Summon(AActor* Boss, APawn* Target, const FSummonSpec& Spec);

	virtual void Tick(float DeltaSeconds) override;

	/** Fade out now and stop hurting (boss reset / death) */
	void Vanish();

	/** Draw the hit shapes */
	static bool bDebugHits;

protected:

	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category="Summon") TObjectPtr<UStaticMesh> SwordMesh;
	UPROPERTY(EditDefaultsOnly, Category="Summon") TObjectPtr<UStaticMesh> SpearMesh;
	UPROPERTY(EditDefaultsOnly, Category="Summon") TObjectPtr<UStaticMesh> AxeMesh;
	UPROPERTY(EditDefaultsOnly, Category="Summon") TObjectPtr<UStaticMesh> ArrowMesh;

	/** Rim glow colour of the weapons / colour of the ground markers */
	UPROPERTY(EditDefaultsOnly, Category="Summon") FLinearColor GlowColor = FLinearColor(0.55f, 0.32f, 1.f);
	UPROPERTY(EditDefaultsOnly, Category="Summon") FLinearColor WarningColor = FLinearColor(1.f, 0.3f, 0.85f);

private:

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WeaponMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WarningMID;

	FSummonSpec Spec;
	TWeakObjectPtr<APawn> Target;

	float Age = 0.f;
	float VanishAge = -1.f;
	bool bHit = false;
	/** Brightness that matches the level's sun (physical exposure) */
	float GlowBase = 1.f;
	/** The mesh's cutting edge is on +X (false: -X) */
	float EdgeSign = 1.f;

	// motion state
	FVector Up = FVector::UpVector;
	FVector Dir = FVector::ForwardVector;	// aim / chop / dash direction
	FVector Point = FVector::ZeroVector;	// strike point on the ground (rain, axe), start point (spear, arrow)
	float GroundZ = 0.f;
	float Reach = 0.f;						// spear thrust distance
	bool bLocked = false;
	bool bStuck = false;
	float StuckAge = 0.f;
	bool bImpactDone = false;
	bool bDripDone = false;
	/** this weapon's paint (brush trail) */
	FLinearColor PaintColor = FLinearColor::White;

	/** Starts the trail if it isn't running (between mesh-local points), or stops it */
	void SetTrail(bool bOn);
	/** The whole weapon along its axis (world) */
	void WeaponSpan(FVector& OutA, FVector& OutB) const;

	// hit sweep: last frame's hit segment
	bool bHavePrev = false;
	FVector PrevA = FVector::ZeroVector;
	FVector PrevB = FVector::ZeroVector;

	void TickSwordSweep(float T, float DeltaSeconds);
	void TickSwordRain(float T, float DeltaSeconds);
	void TickSpear(float T, float DeltaSeconds);
	void TickAxe(float T, float DeltaSeconds);
	void TickArrow(float T, float DeltaSeconds);

	/** Weapon frame: origin, +Z along the weapon, +X along the edge */
	void Place(const FVector& Location, const FVector& Axis, const FVector& EdgeDir);

	/** Segment along the weapon's +Z between Z0 and Z1 (mesh cm, scaled) */
	void Segment(float Z0, float Z1, FVector& OutA, FVector& OutB, float X = 0.f) const;

	/** Swept test of the segment (last frame -> now) against the player's capsule; damages once. Returns true on a hit */
	bool SweepHit(const FVector& A, const FVector& B, float Radius);
	void ResetSweep() { bHavePrev = false; }

	/** Ground ring / bar: true = within Radius (2D) of Center and the feet near the ground there */
	bool AreaHit(const FVector& Center, float Radius);

	void Damage();

	void ShowWarning(const FVector& Center, const FVector& Along, float Length, float Width, bool bRing, float Strength);
	void HideWarning();

	float FindGround(const FVector& At) const;
	APawn* GetTarget() const;
	FVector TargetCenter() const;

	void SetFade(float Fade);
	void SetGlow(float Multiplier);
};
