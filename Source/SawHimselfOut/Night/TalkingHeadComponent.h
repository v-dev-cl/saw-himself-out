#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "CoreMinimal.h"
#include "TalkingHeadComponent.generated.h"

/** A head whose mouth moves with recorded lines. Tools/voices makes the head, and the file with its movements. */
UCLASS()
class SAWHIMSELFOUT_API UTalkingHeadComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UTalkingHeadComponent();

	/** Reads Content/Speech/<Name>.talk.json. */
	bool Learn(const FString& Name);

	/** Moves the mouth as in that line, from its beginning. False if he has never learned it. */
	bool Say(const FString& Line);

	bool IsSaying() const { return Saying != nullptr; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void MoveMouth(float DeltaTime);

	struct FMoves
	{
		TArray<float> Weights; // Shape after shape, frame after frame.
		int32 Frames = 0;
	};
	/** How much of each shape belongs to a moment, between two frames. */
	void Sample(const FMoves& Moves, float Time, TArray<float>& Out) const;

	TMap<FString, FMoves> Lines;
	const FMoves* Saying = nullptr;
	const FMoves* Idle = nullptr;
	TArray<FName> Shapes;
	TArray<float> Shown;
	float Rate = 30.f;
	float SaidFor = 0.f;
	float IdleFor = 0.f;
};
