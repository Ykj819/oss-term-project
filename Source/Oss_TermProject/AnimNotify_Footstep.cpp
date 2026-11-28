#include "AnimNotify_Footstep.h"
#include "Components/SkeletalMeshComponent.h"
#include "Oss_TermProjectCharacter.h"

void UAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (AOss_TermProjectCharacter* Player = MeshComp ? Cast<AOss_TermProjectCharacter>(MeshComp->GetOwner()) : nullptr)
	{
		Player->PlayFootstep(FootBone, VolumeScale, bRollContact);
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
