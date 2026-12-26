#pragma once

#include "CoreMinimal.h"
#include "Night/WalkerCharacter.h"
#include "DeputyCharacter.generated.h"

class USpotLightComponent;

/** One of the two deputies who answer the call. */
UCLASS()
class SAWHIMSELFOUT_API ADeputyCharacter : public AWalkerCharacter
{
	GENERATED_BODY()

public:
	ADeputyCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** Ruiz is the older one with the moustache. */
	void SetIsRuiz(bool bIsRuiz);

	/** Points his flashlight at this. Without one, he points it ahead and sweeps it about. */
	void SetLookingFor(AActor* Who) { LookingFor = Who; }

	DECLARE_MULTICAST_DELEGATE_OneParam(FLockedDoorSignature, ADoorActor*);
	FLockedDoorSignature OnFoundLockedDoor;

protected:
	virtual void OnLockedDoor(ADoorActor* Door) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Deputy")
	TObjectPtr<USpotLightComponent> Flashlight;

	TWeakObjectPtr<AActor> LookingFor;
	FRotator Aim = FRotator::ZeroRotator;
};
