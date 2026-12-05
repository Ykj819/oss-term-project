// Ending: spawned by ALastBoss 5 s after she dies, where she stood. No light, only paint welling up. Interact prompt "BACK TO REAL WORLD" (hand-drawn);
// E -> "!!CONGRATULATION!!" banner, the player stops, and after ReturnDelay the level reloads to the title screen.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "RealWorldPortal.generated.h"

class USphereComponent;

UCLASS()
class OSS_TERMPROJECT_API ARealWorldPortal : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ARealWorldPortal();

	virtual void Tick(float DeltaSeconds) override;

	virtual bool CanInteract_Implementation(AActor* Interactor) const override { return !bUsed; }
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	/** Seconds from E to the title screen */
	UPROPERTY(EditAnywhere, Category="Ending")
	float ReturnDelay = 5.f;

protected:
	virtual void BeginPlay() override;

	/** found by the player's InteractionComponent (query only, blocks nothing) */
	UPROPERTY(VisibleAnywhere, Category="Ending")
	TObjectPtr<USphereComponent> Area;


private:
	bool bUsed = false;
	float Clock = 0.f;
	float NextBurst = 0.f;
};
