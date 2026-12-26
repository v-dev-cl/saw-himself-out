#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HouseSubsystem.generated.h"

class ALampActor;
class USoundAttenuation;
class USoundBase;

DECLARE_MULTICAST_DELEGATE_OneParam(FPowerChangedSignature, bool /*bHasPower*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FNoiseSignature, const FVector& /*Where*/, float /*Radius*/, const AActor* /*Maker*/);

/** What a foot lands on. */
UENUM(BlueprintType)
enum class EGroundKind : uint8
{
	Wood,
	Tile,
	Gravel,
	Leaves
};

/** What the whole house shares: power, light, and who can hear what. */
UCLASS()
class SAWHIMSELFOUT_API UHouseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The board in the hall that gives everyone away. */
	inline static const FVector LoudBoard{520.0, 575.0, 0.0};

	static UHouseSubsystem* Get(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "House")
	void SetPower(bool bOn);

	UFUNCTION(BlueprintPure, Category = "House")
	bool HasPower() const { return bPower; }

	/** Tells anyone listening within the radius, in cm. This is not a sound the player hears. */
	UFUNCTION(BlueprintCallable, Category = "House")
	void MakeNoise(const FVector& Where, float Radius, const AActor* Maker);

	/** How a sound fades with distance and through walls. */
	USoundAttenuation* GetAttenuation(float Reach);

	/** Plays a sound in the room, muffled when there are walls in the way. Reach is where it fades out, in cm. */
	void PlaySoundAt(USoundBase* Sound, const FVector& Where, float Volume = 1.f, float Reach = 1000.f, float Pitch = 1.f);

	EGroundKind GetGroundAt(const FVector& Feet, const AActor* Walker) const;

	/** The sound of one step, by who takes it and what they step on. Who is "Ellen" or "Tom", who also walks like the deputies.
	 *  Returns true if it was the loud floorboard in the hall. Whoever knows it can step over it. */
	bool PlayStep(const TCHAR* Who, const FVector& Feet, float Volume, float Reach, const AActor* Walker, bool bOverLoudBoard = false);

	/** True if a lamp that is on shines on this point. */
	bool IsLitByLamp(const FVector& Point, const AActor* Ignore) const;

	void AddLamp(ALampActor* Lamp);
	void RemoveLamp(ALampActor* Lamp);

	FPowerChangedSignature OnPowerChanged;
	FNoiseSignature OnNoise;

private:
	/** Never the same step twice in a row. */
	int32 LastStep = 0;

	bool bPower = true;

	TArray<TWeakObjectPtr<ALampActor>> Lamps;

	/** One per reach, made when first needed. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<USoundAttenuation>> Attenuations;
};
