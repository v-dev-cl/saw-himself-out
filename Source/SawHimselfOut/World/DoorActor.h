#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "DoorActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EDoorEvent : uint8
{
	/** Started to open. */
	Opened,
	/** Finished closing. */
	Shut,
	/** The player tried it and it wouldn't open. */
	Refused,
	/** The lock gave way. */
	Broken
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDoorEventSignature, class ADoorActor*, Door, EDoorEvent, Event);

/** A hinged door. The actor sits on the hinge at floor level, and the leaf runs along its local X axis. */
UCLASS()
class SAWHIMSELFOUT_API ADoorActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ADoorActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FText GetInteractionPrompt_Implementation(const APawn* User) const override;
	virtual void Interact_Implementation(APawn* User) override;
	virtual FText GetSecondaryPrompt_Implementation(const APawn* User) const override;
	virtual void InteractSecondary_Implementation(APawn* User) override;

	/** Works even on a door that refuses the player, so the story can move any door. */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void SetOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsOpen() const { return bWantsOpen; }

	/** 0 when shut, 1 when fully open. */
	UFUNCTION(BlueprintPure, Category = "Door")
	float GetOpenAmount() const { return OpenAmount; }

	UFUNCTION(BlueprintCallable, Category = "Door")
	void SetLocked(bool bLock);

	UFUNCTION(BlueprintPure, Category = "Door")
	bool IsLocked() const { return bLocked; }

	/** Someone tries the handle of a locked door. */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void Rattle();

	/** Weakens the lock. Returns true if it broke, which also throws the door open. */
	UFUNCTION(BlueprintCallable, Category = "Door")
	bool ForceLock();

	/** True for the side the lock is on: the room the door swings into. */
	bool IsInside(const FVector& Point) const;

	/** Stops the player opening it. The reason is what Ellen thinks when she tries. */
	UFUNCTION(BlueprintCallable, Category = "Door")
	void SetRefusal(bool bRefuse, FText Reason);

	/** Makes using the door do something else, such as answering a knock. An empty prompt goes back to normal. */
	void SetStoryUse(const FText& Prompt, TFunction<void()> Use);

	/** Opens it only this far, from 0 to 1, as if a chain held it. */
	void SetAjar(float Amount);

	UPROPERTY(BlueprintAssignable, Category = "Door")
	FDoorEventSignature OnDoorEvent;

	/** Stretched to the size below. A plain slab with a handle if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	TObjectPtr<UStaticMesh> LeafMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "10"))
	float Width = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "10"))
	float Height = 203.f;

	/** The sign decides which way it swings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	float OpenAngle = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "0.05"))
	float SwingSeconds = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door")
	bool bRefuses = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door", meta = (EditCondition = "bRefuses", MultiLine = "true"))
	FText RefusalText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lock")
	bool bHasLock = false;

	/** How many times it can be forced before it breaks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lock", meta = (ClampMin = "1"))
	int32 LockStrength = 2;

private:
	void PlayDoorSound(const TCHAR* Name, float Volume, float NoiseRadius);
	FVector GetMiddle() const;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UStaticMeshComponent> Leaf;

	UPROPERTY(VisibleAnywhere, Category = "Door")
	TObjectPtr<UStaticMeshComponent> Handle;

	FText StoryPrompt;
	TFunction<void()> StoryUse;
	float OpenLimit = 1.f;
	bool bWantsOpen = false;
	bool bLocked = false;
	float OpenAmount = 0.f;
};
