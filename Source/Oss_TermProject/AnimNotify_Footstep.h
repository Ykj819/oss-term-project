// Footstep anim notify: placed on the foot-contact frames of the locomotion anims (Tools/setup_footsteps.py, track
// "Footsteps"). On the player it calls AOss_TermProjectCharacter::PlayFootstep, which traces under the foot and plays
// the sound set of the surface's physical material (landscape: the dominant paint layer). AEnemyCharacter owners:
// AEnemyCharacter::PlayFootstep (same sets, 3D, softer). Other owners: nothing.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_Footstep.generated.h"

UCLASS(meta = (DisplayName = "Footstep"))
class UAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:

	/** Bone traced down from (foot_l / foot_r) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footstep")
	FName FootBone = TEXT("foot_l");

	/** Multiplies the step volume (e.g. a lighter step) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footstep", meta = (ClampMin = 0))
	float VolumeScale = 1.f;

	/** Contact of the roll anim (back / feet landing): plays while rolling; normal steps are skipped during a roll */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Footstep")
	bool bRollContact = false;

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;
};
