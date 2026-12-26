#pragma once

#include "CoreMinimal.h"
#include "Night/WalkerCharacter.h"
#include "VisitorCharacter.generated.h"

class ADoorActor;
class AEllenCharacter;
class UAudioComponent;
class AReceiverActor;
class USkeletalMeshComponent;
class USpotLightComponent;

UENUM(BlueprintType)
enum class EVisitorState : uint8
{
	/** Standing still. The story can still walk him about. */
	Waiting,
	/** Walking from room to room, drifting towards the player. */
	Searching,
	/** Heard something, or lost sight of her. Goes to look. */
	Investigating,
	/** Felt light on him, or saw it move on a wall. Stops, then turns round to see who is holding it. */
	Turning,
	Chasing,
	/** Trying a locked door. */
	AtLockedDoor,
	Caught,
	/** Somebody is coming. He goes back where he came from. */
	Leaving
};

DECLARE_MULTICAST_DELEGATE(FVisitorCaughtSignature);

/** The man in the sack. Nobody ever learns his name, and the code calls him Tom. Hunts by sight and sound, opens doors, forces locks.
 *  Never runs until he sees her. The first time he plays a burglar: he has a flashlight, takes his time, and goes through the drawers. */
UCLASS()
class SAWHIMSELFOUT_API AVisitorCharacter : public AWalkerCharacter
{
	GENERATED_BODY()

public:
	AVisitorCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Stands and listens for this long first, and then goes to look there. */
	void BeginHunt(float ListenSeconds = 0.f, const FVector& LookFirst = FVector::ZeroVector);

	/** Goes from room to room like someone who wants something, and it isn't her. */
	void BeginBurglary();

	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void EndHunt();

	/** Gets out of the house, and is gone once she can't see him. */
	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void Leave();

	UFUNCTION(BlueprintPure, Category = "Visitor")
	EVisitorState GetState() const { return State; }
	float GetStateSeconds() const { return StateSeconds; }

	/** The door he is trying, if he is. */
	ADoorActor* GetLockedDoor() const { return State == EVisitorState::AtLockedDoor ? LockedDoor.Get() : nullptr; }

	/** Whether he could spot her right now. */
	UFUNCTION(BlueprintPure, Category = "Visitor")
	bool CanSee(const AEllenCharacter* Ellen) const;

	/** Whether her flashlight is shining on him, from any side. */
	UFUNCTION(BlueprintPure, Category = "Visitor")
	bool IsInBeam(const AEllenCharacter* Ellen) const;

	/** Whether his own flashlight is on her. */
	bool IsInHisLight(const AEllenCharacter* Ellen) const;

	/** How close he is to having noticed her, from 0 to 1. */
	float GetSuspicion() const;

	FVisitorCaughtSignature OnCaught;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float SearchSpeed = 115.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float InvestigateSpeed = 155.f;

	/** Slightly faster than she walks, so she can't just outrun him. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speed")
	float ChaseSpeed = 255.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	float SightLit = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	float SightDark = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	float SightDarkCrouched = 140.f;

	/** How long she has to be in view before he reacts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	float NoticeSeconds = 0.8f;

	/** How long a flashlight can rest on his back before he feels it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	float BeamSeconds = 0.3f;

	/** Chance that the next room he searches is the one nearest to her. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "0", ClampMax = "1"))
	float Instinct = 0.5f;

protected:
	virtual void OnLockedDoor(ADoorActor* Door) override;
	/** Not even as a burglar. Anyone who listens could have known. */
	virtual bool StepsOverLoudBoard() const override { return true; }

private:
	void HearNoise(const FVector& Where, float Radius, const AActor* Maker);
	void EnterState(EVisitorState NewState);
	void ChooseNextRoom();
	void LeaveFor(const FVector& AwayFrom);
	void UpdateSenses(const AEllenCharacter* Ellen, float DeltaSeconds);
	bool SeesSpotOf(const AEllenCharacter* Ellen) const;
	bool CanTouch(const AEllenCharacter* Ellen) const;
	AEllenCharacter* FindEllen() const;

	/** His breathing, which tells her he is near before she sees him. */
	UPROPERTY(VisibleAnywhere, Category = "Visitor")
	TObjectPtr<UAudioComponent> Breath;

	/** The sack over his head. */
	UPROPERTY(VisibleAnywhere, Category = "Clothes")
	TObjectPtr<USkeletalMeshComponent> Sack;

	UPROPERTY(VisibleAnywhere, Category = "Visitor")
	TObjectPtr<USpotLightComponent> Flashlight;

	bool bBurglar = false;
	int32 RouteStop = 0;
	int32 DrawersOpened = 0;
	float ListenSeconds = 0.f;
	EVisitorState State = EVisitorState::Waiting;
	TArray<FVector> Rooms;
	/** Places outside, for when she runs. */
	TArray<FVector> Yard;
	FVector LastSeen = FVector::ZeroVector;
	FVector StuckAt = FVector::ZeroVector;
	TWeakObjectPtr<ADoorActor> LockedDoor;
	FVector NoiseAt = FVector::ZeroVector;
	/** Where the light came from. */
	FVector LitFrom = FVector::ZeroVector;
	/** The radio or television he is on his way to turn off. */
	TWeakObjectPtr<AReceiverActor> Playing;

	float StateSeconds = 0.f;
	float LookSeconds = 0.f;
	float SeenSeconds = 0.f;
	float UnseenSeconds = 0.f;
	float RepathSeconds = 0.f;
	float RattleSeconds = 0.f;
	float StuckSeconds = 0.f;
	float BeamFelt = 0.f;
	float SpotSeen = 0.f;
};
