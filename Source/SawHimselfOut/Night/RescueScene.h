#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RescueScene.generated.h"

class ADeputyCharacter;
class ADoorActor;
class AEllenCharacter;
class APoliceCarActor;

/** The police arrive: the car comes up the drive, two deputies get out, and one of them comes to find her. */
UCLASS()
class SAWHIMSELFOUT_API ARescueScene : public AActor
{
	GENERATED_BODY()

public:
	ARescueScene();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** They have found her, and she has had time to look round. */
	bool IsOver() const { return Stage == EStage::Over; }

	/** A deputy is with her. */
	bool HasFoundHer() const { return Stage == EStage::Found || Stage == EStage::Over; }

	APoliceCarActor* GetCar() const { return Car; }
	ADeputyCharacter* GetDeputy(bool bRuiz) const { return bRuiz ? Ruiz : Partner; }

private:
	enum class EStage : uint8 { Driving, GettingOut, Looking, Found, Over };

	void Enter(EStage NewStage);
	ADeputyCharacter* GetOut(bool bDriver);
	bool IsWithHer(const ADeputyCharacter* Deputy) const;
	void OnLockedDoor(ADoorActor* Door);
	/** Shows this line once, this long into the stage. */
	void LineAt(int32 Index, float Seconds, const FText& Speaker, const FText& Text);
	AEllenCharacter* GetEllen() const;

	UPROPERTY(Transient)
	TObjectPtr<APoliceCarActor> Car;

	UPROPERTY(Transient)
	TObjectPtr<ADeputyCharacter> Ruiz;

	UPROPERTY(Transient)
	TObjectPtr<ADeputyCharacter> Partner;

	TWeakObjectPtr<ADoorActor> Locked;

	EStage Stage = EStage::Driving;
	float Seconds = 0.f;
	float WalkAgainIn = 0.f;
	float LockedSeconds = 0.f;
	int32 LinesSaid = 0;
	int32 PartnerStop = 0;
};
