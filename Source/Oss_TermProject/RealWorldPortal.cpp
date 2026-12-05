// Ending portal, see RealWorldPortal.h

#include "RealWorldPortal.h"
#include "HitEffect.h"
#include "HUDBanner.h"
#include "Oss_TermProjectCharacter.h"
#include "Components/SphereComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ARealWorldPortal::ARealWorldPortal()
{
	PrimaryActorTick.bCanEverTick = true;

	Area = CreateDefaultSubobject<USphereComponent>(TEXT("Area"));
	Area->InitSphereRadius(220.f);
	Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Area->SetCollisionResponseToAllChannels(ECR_Overlap);
	Area->SetGenerateOverlapEvents(false);
	RootComponent = Area;

}

void ARealWorldPortal::BeginPlay()
{
	Super::BeginPlay();
	AHitEffect::SpawnPaintBurst(this, GetActorLocation(), FVector::UpVector, 2.f);
}

void ARealWorldPortal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;


	// paint keeps welling up where the painter fell
	if (Clock >= NextBurst)
	{
		NextBurst = Clock + 0.7f;
		const FVector At = GetActorLocation() + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), -40.f);
		AHitEffect::SpawnPaintBurst(this, At, FVector::UpVector, bUsed ? 1.6f : 0.9f);
	}
}

FText ARealWorldPortal::GetInteractionPrompt_Implementation() const
{
	return NSLOCTEXT("RealWorldPortal", "Prompt", "Back to real world");
}

void ARealWorldPortal::Interact_Implementation(AActor* Interactor)
{
	if (bUsed)
	{
		return;
	}
	bUsed = true;

	HUDBanner::ShowImage(this, TEXT("Congratulation"), 90.f, NSLOCTEXT("RealWorldPortal", "Congratulation", "!!CONGRATULATION!!"),
		FLinearColor(1.f, 0.78f, 0.32f), ReturnDelay + 1.f);

	AOss_TermProjectCharacter* Player = Cast<AOss_TermProjectCharacter>(Interactor);
	if (!Player)
	{
		return;
	}
	// the player stands still for the ending
	if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
	{
		Player->DisableInput(PC);
	}
	Player->GetCharacterMovement()->StopMovementImmediately();

	TWeakObjectPtr<AOss_TermProjectCharacter> WeakPlayer(Player);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateLambda([WeakPlayer]()
	{
		if (WeakPlayer.IsValid())
		{
			WeakPlayer->ReturnToTitle();
		}
	}), ReturnDelay, false);
}
