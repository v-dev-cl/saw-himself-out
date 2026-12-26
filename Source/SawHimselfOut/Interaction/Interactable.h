#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

class APawn;

UINTERFACE(BlueprintType)
class SAWHIMSELFOUT_API UInteractable : public UInterface
{
	GENERATED_BODY()
};

/** Anything the player can look at and use. */
class SAWHIMSELFOUT_API IInteractable
{
	GENERATED_BODY()

public:
	/** What the prompt says, such as "Open". Empty means it can't be used right now. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionPrompt(const APawn* User) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(APawn* User);

	/** A second thing to do with it, such as "Lock". Empty when there is none. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetSecondaryPrompt(const APawn* User) const;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void InteractSecondary(APawn* User);
};
