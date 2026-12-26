#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeatherActor.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

UENUM(BlueprintType)
enum class EWeather : uint8
{
	Clear,
	Rain,
	Snow
};

/**
 * Rain or snow around the house, never inside it. The drops stand still as far as the CPU is concerned:
 * their material moves them, so thousands cost almost nothing.
 */
UCLASS()
class SAWHIMSELFOUT_API AWeatherActor : public AActor
{
	GENERATED_BODY()

public:
	AWeatherActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Weather")
	void SetWeather(EWeather NewWeather);

	/** Silent for a scene somewhere else. */
	void SetMuted(bool bMute) { bMuted = bMute; }

	/** Pick Rain or Snow here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	EWeather Weather = EWeather::Rain;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "20000"))
	int32 Drops = 7000;

	/** The ground area it falls on, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weather")
	FBox2D Area = FBox2D(FVector2D(-1500, -900), FVector2D(1800, 2100));

	/** Places with a roof, in cm. Nothing falls here, and it sounds like being indoors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	TArray<FBox2D> Roofs;

private:
	void Rebuild();
	bool IsUnderRoof(const FVector2D& Point) const;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UInstancedStaticMeshComponent> Falling;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> OutsideSound;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> RoofSound;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> WindSound;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> RainMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SnowMaterial;

	UPROPERTY()
	TObjectPtr<UStaticMesh> DropMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> FlakeMesh;

	bool bMuted = false;
	float Loudness = 1.f;
	float Indoors = 1.f;
};
