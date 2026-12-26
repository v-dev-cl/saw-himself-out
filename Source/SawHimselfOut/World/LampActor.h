#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "LampActor.generated.h"

class UBoxComponent;
class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** A lamp that can be switched on and off, and dies when the power does. */
UCLASS()
class SAWHIMSELFOUT_API ALampActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ALampActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	virtual FText GetInteractionPrompt_Implementation(const APawn* User) const override;
	virtual void Interact_Implementation(APawn* User) override;

	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void SetSwitchedOn(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Lamp")
	bool IsSwitchedOn() const { return bSwitchedOn; }

	/** Switched on, and there is power. */
	UFUNCTION(BlueprintPure, Category = "Lamp")
	bool IsShining() const;

	/** True if there is no power, in which case she says so. */
	static bool IsPowerOut(const AActor* Asked, const APawn* User);

	/** True if light from this lamp reaches the point. */
	bool Illuminates(const FVector& Point, const AActor* Ignore) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UStaticMeshComponent> Bulb;

	/** What the bulb of the model itself looks like while the lamp is off. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> DeadBulb;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bSwitchedOn = true;

	/** Off for ceiling lamps, which need a wall switch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bHasOwnSwitch = true;

private:
	void Refresh();
};

/** A wall switch for one or more lamps. */
UCLASS()
class SAWHIMSELFOUT_API ALightSwitchActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ALightSwitchActor();

	virtual FText GetInteractionPrompt_Implementation(const APawn* User) const override;
	virtual void Interact_Implementation(APawn* User) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Switch")
	TObjectPtr<UStaticMeshComponent> Plate;

	/** Bigger than the plate, so it is easy to aim at. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Switch")
	TObjectPtr<UBoxComponent> AimBox;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Switch")
	TArray<TObjectPtr<ALampActor>> Lamps;
};
