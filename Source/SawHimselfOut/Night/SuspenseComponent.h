#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SuspenseComponent.generated.h"

class APostProcessVolume;
class AVisitorCharacter;
class UAudioComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EMood : uint8
{
	/** Only the rain. */
	Quiet,
	Title,
	/** A stranger in the house, being polite. */
	Visit,
	Hunt,
	/** The police are here. */
	Rescue
};

/** The music and the look of the tape. Both get worse the closer Tom is. */
UCLASS()
class SAWHIMSELFOUT_API USuspenseComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USuspenseComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetMood(EMood NewMood);
	void SetVisitor(AVisitorCharacter* Who) { Visitor = Who; }

	/** How much the picture looks like a worn tape when nothing is wrong, from 0 to 1. */
	void SetTape(float Amount) { TapeBase = Amount; }

	/** The picture tears for a moment. */
	void Tear(float Seconds);

	/** 0 when he is far away, 1 when he is after her. */
	UFUNCTION(BlueprintPure, Category = "Suspense")
	float GetTension() const { return Tension; }

	/** How loud one of the four layers is right now, before the music option. */
	float GetLayer(int32 Index) const { return Layers.IsValidIndex(Index) ? LayerNow[Index] : 0.f; }

private:
	float MeasureTension() const;
	void UpdateMusic(float DeltaTime);
	void UpdateTape(float DeltaTime);

	/** Drone, strings, heartbeat and chase. All the same length and started together, so they stay in time. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Layers;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Theme;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Relief;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Tape;

	TWeakObjectPtr<APostProcessVolume> Picture;
	TWeakObjectPtr<AVisitorCharacter> Visitor;

	EMood Mood = EMood::Quiet;
	float Tension = 0.f;
	float LayerNow[4] = {};
	float ThemeNow = 0.f;
	float ReliefNow = 0.f;
	float TapeBase = 0.12f;
	float TapeNow = 0.12f;
	float TearSeconds = 0.f;
};
