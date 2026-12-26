#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RescueScene.generated.h"

class ADeputyCharacter;
class ADoorActor;
class AEllenCharacter;
class APoliceCarActor;

/** The police arrive: the car comes up the drive, two deputies get out, and one of them comes to find her.
 *  On a visit Ruiz comes alone and quietly, and once he is out of the car the story tells him what to do. */
UCLASS()
class SAWHIMSELFOUT_API ARescueScene : public AActor
{
	GENERATED_BODY()

public:
	ARescueScene();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void MakeItAVisit();

	/** Ruiz is out of the car and waits to be told what to do. */
	bool IsVisiting() const { return Stage == EStage::Visiting; }

	/** He walks back to the car, and it backs down the drive. */
	void SendAway();
	bool IsGone() const { return Stage == EStage::Gone; }
	bool IsHeOutOfTheHouse() const;

	/** They have found her, and she has had time to look round. */
	bool IsOver() const { return Stage == EStage::Over; }

	/** A deputy is with her. */
	bool HasFoundHer() const { return Stage == EStage::Found || Stage == EStage::Over; }

	APoliceCarActor* GetCar() const { return Car; }
	ADeputyCharacter* GetDeputy(bool bRuiz) const { return bRuiz ? Ruiz : Partner; }

private:
	enum class EStage : uint8 { Driving, GettingOut, Looking, Found, Over, Visiting, WalkingAway, GettingIn, BackingOut, Gone };

	void Enter(EStage NewStage);
	ADeputyCharacter* GetOut(bool bDriver);
	bool IsWithHer(const ADeputyCharacter* Deputy) const;
	void OnLockedDoor(ADoorActor* Door);
	/** Shows this line once, this long into the stage. */
	void LineAt(int32 Index, float Seconds, const FText& Speaker, const FText& Text, ADeputyCharacter* Who = nullptr);
	AEllenCharacter* GetEllen() const;

	UPROPERTY(Transient)
	TObjectPtr<APoliceCarActor> Car;

	UPROPERTY(Transient)
	TObjectPtr<ADeputyCharacter> Ruiz;

	UPROPERTY(Transient)
	TObjectPtr<ADeputyCharacter> Partner;

	TWeakObjectPtr<ADoorActor> Locked;

	EStage Stage = EStage::Driving;
	bool bVisit = false;
	float Seconds = 0.f;
	float WalkAgainIn = 0.f;
	float LockedSeconds = 0.f;
	int32 LinesSaid = 0;
	int32 PartnerStop = 0;
};
