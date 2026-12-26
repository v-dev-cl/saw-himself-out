#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EllenCharacter.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UInteractionComponent;
class UPhoneComponent;
class UPointLightComponent;
class USpotLightComponent;
struct FInputActionValue;

/** The player: first-person walking, crouching, a flashlight, and using things. */
UCLASS()
class SAWHIMSELFOUT_API AEllenCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEllenCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintCallable, Category = "Flashlight")
	void SetFlashlight(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Flashlight")
	bool IsFlashlightOn() const;

	/** Where the light leaves the flashlight, and where it points. */
	FVector GetBeamStart() const;
	FVector GetBeamDirection() const;

	/** What is left in the flashlight, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Flashlight")
	float GetBattery() const { return Battery; }

	UFUNCTION(BlueprintCallable, Category = "Flashlight")
	void AddBattery(float Amount);

	/** How long a full battery lasts with the light on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flashlight", meta = (ClampMin = "1"))
	float BatterySeconds = 150.f;

	/** For the tutorial, which needs one that is nearly empty. */
	void SetBattery(float Amount) { Battery = Amount; }

	UInteractionComponent* GetInteraction() const { return Interaction; }
	UPhoneComponent* GetPhone() const { return Phone; }
	UCameraComponent* GetCamera() const { return Camera; }

	/** Before she finds it, there is no flashlight to turn on. */
	void SetHasFlashlight(bool bHas) { bHasFlashlight = bHas; }
	bool HasFlashlight() const { return bHasFlashlight; }

	/** Lies in bed with her head here, and gets up when the player starts to walk. */
	void LieDown(const FVector& Head);
	void GetUp();
	bool IsLying() const { return bLying; }

	/** Walks slower with her arms full. */
	void SetCarrying(bool bCarry);
	bool IsCarrying() const { return bCarrying; }

	/** Easy to see: her flashlight or her phone is on, or she is standing in lamplight. */
	UFUNCTION(BlueprintPure, Category = "Hiding")
	bool IsLit() const;

	/** How far away her walking can be heard, in cm. Crouching is nearly silent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	float WalkNoise = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hiding")
	float CrouchNoise = 70.f;

private:
	/** The controls are built in code, so there are no input assets to keep in step. */
	void CreateInputActions();

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnInteract();
	void OnInteractSecondary();
	void UpdateFootsteps();
	void UpdateCamera(float DeltaSeconds);
	void UpdateFlashlight(float DeltaSeconds);
	void OnToggleFlashlight();
	void OnCrouchPressed();
	void OnCrouchReleased();
	void OnPhonePressed();
	void OnPhoneReleased();
	void OnReadPressed();
	void OnReadReleased();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpotLightComponent> Flashlight;

	/** The screen of the phone, on whatever is right in front of her. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> PhoneLight;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPhoneComponent> Phone;

	UPROPERTY(EditAnywhere, Category = "Controls", meta = (ClampMin = "0.01"))
	float LookSensitivity = 0.5f;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Controls;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SecondaryAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FlashlightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SilenceAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReadAction;

	bool bCarrying = false;
	bool bHasFlashlight = true;
	bool bLying = false;
	/** From standing to lying, from 0 to 1. */
	float LyingAmount = 0.f;
	FVector LyingHead = FVector::ZeroVector;
	FVector LastStep = FVector::ZeroVector;
	FRotator FlashlightAim = FRotator::ZeroRotator;
	float Battery = 1.f;
	float EyeHeightNow = 74.f;
	float StepPhase = 0.f;
	float StepStrength = 0.f;
	float Glare = 1.f;
};
