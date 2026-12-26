#pragma once

#include "CoreMinimal.h"
#include "Night/WalkerCharacter.h"
#include "VisitorCharacter.generated.h"

class ADoorActor;
class AEllenCharacter;
class UAudioComponent;
class AReceiverActor;
class USkeletalMeshComponent;

UENUM(BlueprintType)
enum class EVisitorState : uint8
{
	/** Not hunting. The story can still walk him about. */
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
	/** The police are here. He goes back where he came from. */
	Leaving
};

DECLARE_MULTICAST_DELEGATE(FVisitorCaughtSignature);

/** Tom. Hunts by sight and sound, opens doors, forces locks. Never runs until he sees her.
 *  Earlier in the evening he is a polite man with a face, who looks round the house. */
UCLASS()
class SAWHIMSELFOUT_API AVisitorCharacter : public AWalkerCharacter
{
	GENERATED_BODY()

public:
	AVisitorCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void BeginHunt();

	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void EndHunt();

	/** Gets out of the house, and is gone once she can't see him. */
	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void Leave();

	/** With the sack he is the thing from under the house. Without it he is the man who came to see it. */
	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void SetMasked(bool bMasked);

	/** He leaves his boots on the mat, out of politeness. */
	UFUNCTION(BlueprintCallable, Category = "Visitor")
	void SetBoots(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Visitor")
	EVisitorState GetState() const { return State; }

	/** Whether he could spot her right now. */
	UFUNCTION(BlueprintPure, Category = "Visitor")
	bool CanSee(const AEllenCharacter* Ellen) const;

	/** Whether her flashlight is shining on him, from any side. */
	UFUNCTION(BlueprintPure, Category = "Visitor")
	bool IsInBeam(const AEllenCharacter* Ellen) const;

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
