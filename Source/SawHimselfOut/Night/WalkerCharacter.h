#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WalkerCharacter.generated.h"

class AAIController;
class ADoorActor;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** A man in clothes who finds his way through the house, opens doors, and can be heard walking. */
UCLASS(Abstract)
class SAWHIMSELFOUT_API AWalkerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AWalkerCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Walks there, or as near as he can stand. */
	void WalkTo(const FVector& Where, float Speed);

	/** Stays about this far behind someone, and stops when they stop. */
	void Follow(AActor* Who, float Distance, float Speed);

	/** Looks this way whenever he stands still. */
	void Face(AActor* Who);
	void Face(const FVector& Where);

	void StandStill();
	bool HasArrived() const;

	/** Says a recorded line out loud. */
	virtual void Say(const FString& Line, USoundBase* Voice);

	/** Steps he has taken so far, counted as each foot lands. */
	int32 GetStepCount() const { return StepCount; }

	FVector GetEyes() const;

	/** Nothing solid between his eyes and that point. */
	bool HasClearView(const FVector& Point, const AActor* Ignore = nullptr) const;

protected:
	/** Knows which board in the hall is the loud one. */
	virtual bool StepsOverLoudBoard() const { return false; }

	/** Only one of these can be open in front of him at a time, and what he does about a locked one depends on who he is. */
	virtual void OnLockedDoor(ADoorActor* Door) {}

	void GoTo(const FVector& Where);
	void Wear(const TCHAR* OutfitPath);
	/** Hangs something on his head. The offset is right, forward and up from the top of his neck, in cm. */
	void PutOnHead(USceneComponent* Part, const FVector& Offset, float Scale = 1.f) const;
	AAIController* GetAI() const;

	UPROPERTY(VisibleAnywhere, Category = "Clothes")
	TObjectPtr<USkeletalMeshComponent> Outfit;

	UPROPERTY(VisibleAnywhere, Category = "Clothes")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Clothes")
	TObjectPtr<UStaticMeshComponent> Hat;

	FVector Goal = FVector::ZeroVector;
	float StepVolume = 1.8f;
	float StepReach = 2200.f;
	float VoiceVolume = 2.2f;
	float VoiceReach = 1500.f;

private:
	void HandleDoorAhead();
	void UpdateFootsteps(float DeltaSeconds);

	TArray<TWeakObjectPtr<ADoorActor>> Doors;
	TWeakObjectPtr<AActor> Following;
	TWeakObjectPtr<AActor> FacingActor;
	FVector FacingPoint = FVector::ZeroVector;
	bool bFacesPoint = false;
	float FollowDistance = 0.f;
	float FollowIn = 0.f;

	int32 StepCount = 0;
	float SinceStep = 0.f;
	/** How far each foot is in front of him, and whether it is swinging forward. */
	float FootAhead[2] = {};
	bool bFootSwinging[2] = {};
};
