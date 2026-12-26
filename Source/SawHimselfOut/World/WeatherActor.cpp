#include "World/WeatherActor.h"

#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** How high the drops start. Matches FallHeight in the material, set in Tools/build_house.py. */
	constexpr float FallHeight = 900.f;
	constexpr float GroundLevel = -40.f;
}

AWeatherActor::AWeatherActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// These are modelled at their real size. If they were scaled down, Unreal would scale down its allowance for the fall
	// too, and hide them.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Drop(TEXT("/Game/Models/RainDrop/RainDrop/StaticMeshes/RainDrop.RainDrop"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Flake(TEXT("/Game/Models/SnowFlake/SnowFlake/StaticMeshes/SnowFlake.SnowFlake"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rain(TEXT("/Game/Materials/MI_Rain.MI_Rain"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Snow(TEXT("/Game/Materials/MI_Snow.MI_Snow"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Outside(TEXT("/Game/Audio/Rain_Outside.Rain_Outside"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Trees(TEXT("/Game/Audio/Wind.Wind"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Roof(TEXT("/Game/Audio/Rain_Roof.Rain_Roof"));
	DropMesh = Drop.Object;
	FlakeMesh = Flake.Object;
	RainMaterial = Rain.Object;
	SnowMaterial = Snow.Object;

	Falling = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Falling"));
	SetRootComponent(Falling);
	Falling->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Falling->SetCastShadow(false);
	Falling->SetCanEverAffectNavigation(false);
	Falling->bAffectDistanceFieldLighting = false;
	Falling->bVisibleInRayTracing = false;

	const auto MakeSound = [this](const TCHAR* Name, USoundBase* Sound)
	{
		UAudioComponent* Audio = CreateDefaultSubobject<UAudioComponent>(Name);
		Audio->SetupAttachment(RootComponent);
		Audio->SetSound(Sound);
		Audio->bAutoActivate = false;
		Audio->bAllowSpatialization = false;
		return Audio;
	};
	OutsideSound = MakeSound(TEXT("OutsideSound"), Outside.Object);
	RoofSound = MakeSound(TEXT("RoofSound"), Roof.Object);
	WindSound = MakeSound(TEXT("WindSound"), Trees.Object);
	WindSound->SetVolumeMultiplier(0.01f);
}

void AWeatherActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void AWeatherActor::BeginPlay()
{
	Super::BeginPlay();
	SetWeather(Weather);
}

void AWeatherActor::SetWeather(EWeather NewWeather)
{
	Weather = NewWeather;
	Rebuild();
	if (HasActorBegunPlay() || IsActorBeginningPlay())
	{
		// Snow is silent.
		OutsideSound->SetActive(Weather == EWeather::Rain, /*bReset=*/true);
		RoofSound->SetActive(Weather == EWeather::Rain, /*bReset=*/true);
		WindSound->SetActive(true);
	}
}

bool AWeatherActor::IsUnderRoof(const FVector2D& Point) const
{
	return Roofs.ContainsByPredicate([&Point](const FBox2D& Roof) { return Roof.IsInside(Point); });
}

void AWeatherActor::Rebuild()
{
	Falling->ClearInstances();
	Falling->SetVisibility(Weather != EWeather::Clear);
	if (Weather == EWeather::Clear)
	{
		return;
	}

	const bool bSnow = Weather == EWeather::Snow;
	Falling->SetStaticMesh(bSnow ? FlakeMesh : DropMesh);
	Falling->SetMaterial(0, bSnow ? SnowMaterial : RainMaterial);

	// The same seed every time, so the level doesn't change each time it is saved.
	FRandomStream Random(1014);
	TArray<FTransform> Places;
	Places.Reserve(Drops);
	for (int32 i = 0; i < Drops; ++i)
	{
		const FVector2D Point(Random.FRandRange(Area.Min.X, Area.Max.X), Random.FRandRange(Area.Min.Y, Area.Max.Y));
		if (!IsUnderRoof(Point))
		{
			Places.Emplace(FRotator(0.f, Random.FRandRange(0.f, 90.f), 0.f), FVector(Point, GroundLevel + FallHeight));
		}
	}
	Falling->AddInstances(Places, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);
}

void AWeatherActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}
	FVector Ear;
	FRotator View;
	Player->GetPlayerViewPoint(Ear, View);
	Indoors = FMath::FInterpTo(Indoors, IsUnderRoof(FVector2D(Ear)) ? 1.f : 0.f, DeltaSeconds, 3.f);
	Loudness = FMath::FInterpConstantTo(Loudness, bMuted ? 0.0001f : 1.f, DeltaSeconds, 3.f);
	WindSound->SetVolumeMultiplier(FMath::Lerp(0.5f, 0.07f, Indoors) * Loudness);
	RoofSound->SetVolumeMultiplier(FMath::Max(0.01f, 0.2f * Indoors) * Loudness);
	OutsideSound->SetVolumeMultiplier(FMath::Lerp(0.55f, 0.05f, Indoors) * Loudness);
}
