#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

/** Finds the usable thing in the middle of the player's view, and uses it on request. */
UCLASS(ClassGroup = "SawHimselfOut", meta = (BlueprintSpawnableComponent))
class SAWHIMSELFOUT_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Looks again right now. Runs every frame on its own. */
	void UpdateFocus();

	/** Returns false if there was nothing to use. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool TryInteract();

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool TryInteractSecondary();

	UFUNCTION(BlueprintPure, Category = "Interaction")
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	/** Empty when nothing usable is in view. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetSecondaryPrompt() const;

	/** How far the player can reach, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0"))
	float Reach = 180.f;

private:
	TWeakObjectPtr<AActor> FocusedActor;
};
