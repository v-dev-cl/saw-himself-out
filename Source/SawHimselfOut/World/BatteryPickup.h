#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "BatteryPickup.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** Spare batteries for the flashlight. */
UCLASS()
class SAWHIMSELFOUT_API ABatteryPickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ABatteryPickup();

	virtual FText GetInteractionPrompt_Implementation(const APawn* User) const override;
	virtual void Interact_Implementation(APawn* User) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Batteries")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Bigger than the batteries, so they are easy to aim at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Batteries")
	TObjectPtr<UBoxComponent> AimBox;

	/** How much of a full battery these hold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Batteries", meta = (ClampMin = "0", ClampMax = "1"))
	float Charge = 0.6f;
};
