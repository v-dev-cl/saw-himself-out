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

	/** Up in her arms, or back on the floor. Where is forward, right and up from her eyes, in cm: held low against her chest,
	 *  so she can still see over it. */
	void SetCarried(USceneComponent* By, const FVector& Where = FVector(46.f, 0.f, -56.f), const FRotator& Turn = FRotator::ZeroRotator);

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
