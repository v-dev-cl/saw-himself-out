#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "StoryItem.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** Something in the house the story can make usable, show or hide. On its own it is just a thing standing there. */
UCLASS()
class SAWHIMSELFOUT_API AStoryItem : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AStoryItem();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	virtual FText GetInteractionPrompt_Implementation(const APawn* User) const override;
	virtual void Interact_Implementation(APawn* User) override;

	/** From now on it can be used, until it is told otherwise. */
	void SetUse(const FText& NewPrompt, TFunction<void()> NewUse);
	void ClearUse();
	bool CanBeUsed() const { return bUsable; }

	void SetShown(bool bShow);
	bool IsShown() const { return !IsHidden(); }

	/** Up in her arms, or back on the floor. */
	void SetCarried(USceneComponent* By);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item")
	TObjectPtr<UStaticMeshComponent> Body;

	/** A little bigger than the thing itself, so small ones are easy to aim at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item")
	TObjectPtr<UBoxComponent> AimBox;

	/** People bump into it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	bool bSolid = false;

	/** Only there once the story puts it there. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	bool bStartsHidden = false;

private:
	void Refresh();

	FText Prompt;
	TFunction<void()> Use;
	bool bUsable = false;
	bool bCarried = false;
};
