#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PoliceCarActor.generated.h"

class UAudioComponent;
class UBoxComponent;
class UPointLightComponent;
class USpotLightComponent;
class UStaticMeshComponent;

/** The sheriff's car. Drives up, stops, and stands there flashing. Local +Y is its front, as in the model. */
UCLASS()
class SAWHIMSELFOUT_API APoliceCarActor : public AActor
{
	GENERATED_BODY()

public:
	APoliceCarActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Drives in a straight line, and stops early for anyone standing in the way. */
	void DriveTo(const FVector& Where);

	bool HasStopped() const { return bStopped; }

	/** Backs down the drive, and is gone at the end of it. */
	void BackOutTo(const FVector& Where);

	/** Without the siren. Nobody is dying. */
	void ComeQuietly();

	void SetDoorsOpen(bool bOpen);

	/** Where someone stands who has just got out. */
	FVector GetBesideDoor(bool bDriver) const;

	/** Where he sits. */
	FVector GetSeat(bool bDriver) const;

	void StopSiren();

private:
	bool IsSomeoneAhead(float Within) const;
	void Flash();

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	/** Shown only while they move. A shut door is part of the body. */
	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> Doors;

	/** The dark inside of the car behind an open door. */
	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> Holes;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UBoxComponent> Solid;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<USpotLightComponent>> Headlights;

	/** Red, then blue. */
	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<UPointLightComponent>> Beacons;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> Glows;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UAudioComponent> Engine;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UAudioComponent> Gravel;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UAudioComponent> Siren;

	FVector Destination = FVector::ZeroVector;
	float Speed = 0.f;
	float DoorAmount = 0.f;
	bool bDoorsOpen = false;
	bool bDriving = false;
	bool bBackwards = false;
	bool bBraking = false;
	bool bStopped = false;
};
