// A fading ribbon swept by a segment (weapon blade, claws): while active, the segment Base -> Tip (local to a component /
// socket) is sampled every frame; the samples are joined by a Catmull-Rom curve into a world-space procedural mesh
// (M_WeaponTrail: additive, vertex colour RGB * A). Strands > 0 draws that many thin parallel lines (claw marks)
// instead of a filled sheet. Used by UCombatFXComponent (player weapon) and AWolfBoss (claws).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MotionTrailComponent.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class UMotionTrailComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UMotionTrailComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Starts sampling. Base / Tip are local to Source (at Socket if set). Alpha = opacity at the tip */
	void Begin(USceneComponent* Source, FName Socket, const FVector& LocalBase, const FVector& LocalTip, const FLinearColor& Color,
		float Alpha, float Life, int32 Strands = 0);

	/** Stops sampling; what is left fades out */
	void End();

	bool IsActive() const { return bSampling; }

private:

	struct FPoint
	{
		FVector Base;
		FVector Tip;
		float Time;
	};
	TArray<FPoint> Points;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> Material;

	TWeakObjectPtr<USceneComponent> Source;
	FName Socket;
	FVector LocalBase = FVector::ZeroVector;
	FVector LocalTip = FVector::ZeroVector;
	FLinearColor Color = FLinearColor::White;
	float Alpha = 0.5f;
	float Life = 0.15f;
	int32 Strands = 0;
	bool bSampling = false;

	void Rebuild();
};
