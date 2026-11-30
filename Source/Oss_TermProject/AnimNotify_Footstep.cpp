#include "AnimNotify_Footstep.h"
#include "Components/SkeletalMeshComponent.h"
#include "Oss_TermProjectCharacter.h"
#include "EnemyCharacter.h"

void UAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (AOss_TermProjectCharacter* Player = Cast<AOss_TermProjectCharacter>(Owner))
	{
		Player->PlayFootstep(FootBone, VolumeScale, bRollContact);
	}
	else if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(Owner))
	{
		// enemies on the mannequin locomotion anims (not the player's roll contacts)
		if (!bRollContact)
		{
			Enemy->PlayFootstep(FootBone, VolumeScale);
		}
	}
}

FString UAnimNotify_Footstep::GetNotifyName_Implementation() const
{
	if (bRollContact)
	{
		return FString::Printf(TEXT("Roll %s"), *FootBone.ToString());
	}
	return FootBone == TEXT("foot_r") ? TEXT("Step R") : TEXT("Step L");
}
