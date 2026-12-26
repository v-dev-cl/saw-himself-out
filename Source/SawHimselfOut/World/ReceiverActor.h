#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "ReceiverActor.generated.h"

class UAudioComponent;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** A television or radio that only finds static. It is loud, so it draws Tom, who turns it off. */
UCLASS()
class SAWHIMSELFOUT_API AReceiverActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AReceiverActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FText GetInteractionPrompt_Implementation(const APawn* User) const override;
	virtual void Interact_Implementation(APawn* User) override;

	UFUNCTION(BlueprintCallable, Category = "Receiver")
	void SetOn(bool bNewOn);

	/** On, and it has power or runs on batteries. */
	UFUNCTION(BlueprintPure, Category = "Receiver")
	bool IsPlaying() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Receiver")
	TObjectPtr<UStaticMeshComponent> Body;

	/** The glass, shown only while it plays. Empty for a radio. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Receiver")
	TObjectPtr<UStaticMeshComponent> Screen;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Receiver")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Receiver")
	TObjectPtr<UAudioComponent> Audio;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Receiver")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Receiver")
	bool bOn = false;

	/** Off for a radio with batteries, which still works in a power cut. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Receiver")
	bool bNeedsPower = true;

	/** Brightness of the glow in candelas. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Receiver")
	float GlowStrength = 0.f;

	/** How far away Tom hears it, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Receiver")
	float NoiseRadius = 1500.f;

private:
	void Refresh();

	float NoiseIn = 0.f;
};
