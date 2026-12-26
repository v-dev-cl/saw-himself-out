#pragma once

#include "CoreMinimal.h"
#include "Night/WalkerCharacter.h"
#include "DeputyCharacter.generated.h"

class USpotLightComponent;
class UTalkingHeadComponent;

/** One of the two deputies who answer the calls. Their mouths move when they talk. */
UCLASS()
class SAWHIMSELFOUT_API ADeputyCharacter : public AWalkerCharacter
{
	GENERATED_BODY()

public:
	ADeputyCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Say(const FString& Line, USoundBase* Voice) override;

	/** Ruiz is the older one with the moustache. */
	void SetIsRuiz(bool bIsRuiz);

	/** Points his flashlight at this. Without one, he points it ahead and sweeps it about. */
	void SetLookingFor(AActor* Who) { LookingFor = Who; }

	void SetFlashlight(bool bOn);
	const UTalkingHeadComponent* GetTalkingHead() const { return Talking; }

	DECLARE_MULTICAST_DELEGATE_OneParam(FLockedDoorSignature, ADoorActor*);
	FLockedDoorSignature OnFoundLockedDoor;

protected:
	virtual void OnLockedDoor(ADoorActor* Door) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Deputy")
	TObjectPtr<USpotLightComponent> Flashlight;

	UPROPERTY(VisibleAnywhere, Category = "Deputy")
	TObjectPtr<UTalkingHeadComponent> Talking;

	TWeakObjectPtr<AActor> LookingFor;
	FRotator Aim = FRotator::ZeroRotator;
};
