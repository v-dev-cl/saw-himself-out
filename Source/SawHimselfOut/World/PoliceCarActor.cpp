#include "World/PoliceCarActor.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "World/HouseSubsystem.h"

namespace
{
	// From Tools/make_models.py, in cm. Its +X is the car's left, which is -X here.
	constexpr float FrontWheels = 152.f, RearWheels = -142.f, Track = 80.f, WheelRadius = 34.f;
	constexpr float HingeForward = 85.5f, HingeSide = 98.5f, DoorLength = 115.f;
	constexpr float Cruise = 950.f;
	constexpr float Reverse = 520.f;
	constexpr float Braking = 330.f;
	constexpr float Halflength = 280.f;
}

APoliceCarActor::APoliceCarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/Models/PoliceCar/PoliceCar/StaticMeshes/PoliceCar.PoliceCar"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WheelMesh(TEXT("/Game/Models/PoliceWheel/PoliceWheel/StaticMeshes/PoliceWheel.PoliceWheel"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LeftDoor(TEXT("/Game/Models/PoliceDoorLeft/PoliceDoorLeft/StaticMeshes/PoliceDoorLeft.PoliceDoorLeft"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RightDoor(TEXT("/Game/Models/PoliceDoorRight/PoliceDoorRight/StaticMeshes/PoliceDoorRight.PoliceDoorRight"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Black(TEXT("/Game/Materials/MI_Coat.MI_Coat"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RedGlow(TEXT("/Game/Materials/MI_BeaconRed.MI_BeaconRed"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BlueGlow(TEXT("/Game/Materials/MI_BeaconBlue.MI_BeaconBlue"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WhiteGlow(TEXT("/Game/Materials/MI_Headlight.MI_Headlight"));

	const auto MakePart = [this](const FString& Name, UStaticMesh* Shape)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Shape);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Part;
	};
	Body = MakePart(TEXT("Body"), BodyMesh.Object);
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Wheel = MakePart(FString::Printf(TEXT("Wheel%d"), i), WheelMesh.Object);
		Wheel->SetRelativeLocation(FVector(i % 2 ? Track : -Track, i < 2 ? FrontWheels : RearWheels, WheelRadius));
		Wheels.Add(Wheel);
	}
	USpotLightComponent* Far = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightsFar"));
	Far->SetupAttachment(RootComponent);
	Far->SetRelativeLocationAndRotation(FVector(0.f, 305.f, 60.f), FRotator(-3.5f, 90.f, 0.f));
	Far->SetIntensityUnits(ELightUnits::Candelas);
	Far->SetIntensity(480.f);
	Far->SetInnerConeAngle(17.f);
	Far->SetOuterConeAngle(37.f);
	Far->SetAttenuationRadius(4500.f);
	Far->SetSourceRadius(12.f);
	Far->SetLightColor(FLinearColor(1.f, 0.93f, 0.80f));
	Far->SetVolumetricScatteringIntensity(0.9f);
	Headlights.Add(Far);

	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? 1.f : -1.f;  // It faces +Y, so its left is +X.
		UStaticMeshComponent* Door = MakePart(FString::Printf(TEXT("Door%d"), i), i == 0 ? LeftDoor.Object : RightDoor.Object);
		Door->SetRelativeLocation(FVector(Side * HingeSide, HingeForward, 0.f));
		Door->SetVisibility(false);
		Doors.Add(Door);

		UStaticMeshComponent* Hole = MakePart(FString::Printf(TEXT("Hole%d"), i), Cube.Object);
		Hole->SetRelativeLocation(FVector(Side * 96.f, HingeForward - DoorLength / 2.f, 63.f));
		Hole->SetRelativeScale3D(FVector(0.08f, DoorLength / 100.f - 0.02f, 0.54f));
		Hole->SetMaterial(0, Black.Object);
		Hole->SetVisibility(false);
		Holes.Add(Hole);

		USpotLightComponent* Headlight = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("Headlight%d"), i));
		Headlight->SetupAttachment(RootComponent);
		Headlight->SetRelativeLocationAndRotation(FVector(Side * 61.f, 272.f, 62.f), FRotator(-3.5f, 90.f - Side * 2.f, 0.f));
		Headlight->SetIntensityUnits(ELightUnits::Candelas);
		Headlight->SetIntensity(230.f);
		Headlight->SetInnerConeAngle(16.f);
		Headlight->SetOuterConeAngle(34.f);
		// Only the start of the beam, in the rain. One light in the middle does the rest, because shadows are expensive.
		Headlight->SetAttenuationRadius(620.f);
		Headlight->SetCastShadows(false);
		Headlight->SetSourceRadius(7.f);
		Headlight->SetLightColor(FLinearColor(1.f, 0.93f, 0.80f));
		Headlight->SetVolumetricScatteringIntensity(1.2f);
		Headlights.Add(Headlight);

		// The glass itself lights up, slightly in front of the dark one in the model.
		UStaticMeshComponent* Lit = MakePart(FString::Printf(TEXT("HeadlightGlow%d"), i), Cube.Object);
		Lit->SetRelativeLocation(FVector(Side * 61.f, 264.2f, 62.f));
		Lit->SetRelativeScale3D(FVector(0.33f, 0.03f, 0.10f));
		Lit->SetMaterial(0, WhiteGlow.Object);
		Lit->SetCastShadow(false);

		UStaticMeshComponent* Glow = MakePart(FString::Printf(TEXT("BeaconGlow%d"), i), Cube.Object);
		// Red sits on the car's right, which is -X.
		Glow->SetRelativeLocation(FVector(i == 0 ? -38.f : 38.f, -36.f, 154.8f));
		Glow->SetRelativeScale3D(FVector(0.445f, 0.276f, 0.10f));
		Glow->SetMaterial(0, i == 0 ? RedGlow.Object : BlueGlow.Object);
		Glow->SetCastShadow(false);
		Glows.Add(Glow);

		UPointLightComponent* Beacon = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Beacon%d"), i));
		Beacon->SetupAttachment(RootComponent);
		Beacon->SetRelativeLocation(FVector(i == 0 ? -38.f : 38.f, -36.f, 182.f));
		Beacon->SetIntensityUnits(ELightUnits::Candelas);
		Beacon->SetIntensity(130.f);
		Beacon->SetAttenuationRadius(2900.f);
		Beacon->SetSourceRadius(14.f);
		Beacon->SetLightColor(i == 0 ? FLinearColor(1.f, 0.035f, 0.02f) : FLinearColor(0.03f, 0.10f, 1.f));
		Beacon->SetVolumetricScatteringIntensity(2.f);
		Beacons.Add(Beacon);
	}

	Solid = CreateDefaultSubobject<UBoxComponent>(TEXT("Solid"));
	Solid->SetupAttachment(RootComponent);
	Solid->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Solid->SetBoxExtent(FVector(98.f, 270.f, 66.f));
	Solid->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Solid->SetCanEverAffectNavigation(false);

	const auto MakeSound = [this](const TCHAR* Name, const TCHAR* Path)
	{
		const ConstructorHelpers::FObjectFinder<USoundBase> Sound(Path);
		UAudioComponent* Audio = CreateDefaultSubobject<UAudioComponent>(Name);
		Audio->SetupAttachment(RootComponent);
		Audio->SetSound(Sound.Object);
		Audio->bAutoActivate = false;
		return Audio;
	};
	Engine = MakeSound(TEXT("Engine"), TEXT("/Game/Audio/Car_Engine.Car_Engine"));
	Gravel = MakeSound(TEXT("Gravel"), TEXT("/Game/Audio/Car_Gravel.Car_Gravel"));
	Siren = MakeSound(TEXT("Siren"), TEXT("/Game/Audio/Siren_Near.Siren_Near"));
}

void APoliceCarActor::BeginPlay()
{
	Super::BeginPlay();
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		Engine->AttenuationSettings = House->GetAttenuation(4500.f);
		Gravel->AttenuationSettings = House->GetAttenuation(3500.f);
		Siren->AttenuationSettings = House->GetAttenuation(9000.f);
	}
	Engine->SetVolumeMultiplier(0.9f);
	Engine->Play();
	Gravel->Play();
	Siren->SetVolumeMultiplier(0.55f);
	Siren->FadeIn(1.5f, 0.55f);
	Flash();
}

void APoliceCarActor::DriveTo(const FVector& Where)
{
	Destination = Where;
	Speed = Cruise;
	bDriving = true;
	SetActorRotation(FRotator(0.f, (Where - GetActorLocation()).Rotation().Yaw - 90.f, 0.f));
}

void APoliceCarActor::BackOutTo(const FVector& Where)
{
	Destination = Where;
	Speed = 0.f;
	bDriving = bBackwards = true;
	bBraking = bStopped = false;
	Gravel->Play();
}

void APoliceCarActor::ComeQuietly()
{
	Siren->Stop();
}

bool APoliceCarActor::IsSomeoneAhead(float Within) const
{
	const APawn* Ellen = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Ellen)
	{
		return false;
	}
	FVector Local = GetActorTransform().InverseTransformPosition(Ellen->GetActorLocation());
	Local.Y *= bBackwards ? -1.0 : 1.0;
	return FMath::Abs(Local.X) < 145.f && Local.Y > 0.f && Local.Y < Halflength + Within;
}

void APoliceCarActor::StopSiren()
{
	Siren->FadeOut(0.5f, 0.f);
}

void APoliceCarActor::SetDoorsOpen(bool bOpen)
{
	bDoorsOpen = bOpen;
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Car_Door.Car_Door")), GetBesideDoor(true), 1.f, 2600.f, bOpen ? 1.12f : 0.95f);
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Car_Door.Car_Door")), GetBesideDoor(false), 0.8f, 2600.f, bOpen ? 1.2f : 1.f);
	}
}

FVector APoliceCarActor::GetSeat(bool bDriver) const
{
	return GetActorTransform().TransformPosition(FVector(bDriver ? 48.f : -48.f, 20.f, 0.f));
}

FVector APoliceCarActor::GetBesideDoor(bool bDriver) const
{
	return GetActorTransform().TransformPosition(FVector(bDriver ? 165.f : -165.f, 5.f, 0.f));
}

void APoliceCarActor::Flash()
{
	// Two quick flashes on one side, then two on the other.
	const float Phase = FMath::Frac(GetWorld()->GetTimeSeconds() * 1.35f);
	for (int32 i = 0; i < 2; ++i)
	{
		const float Mine = FMath::Frac(Phase + 0.5f * i);
		const bool bLit = Mine < 0.13f || (Mine > 0.20f && Mine < 0.36f);
		Beacons[i]->SetVisibility(bLit);
		Glows[i]->SetVisibility(bLit);
	}
}

void APoliceCarActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Flash();

	if (bDriving)
	{
		const float Left = FVector::Dist2D(Destination, GetActorLocation());
		const float NeededToStop = Speed * Speed / (2.f * Braking);
		const bool bBrake = (Left <= NeededToStop && !bBackwards) || IsSomeoneAhead(NeededToStop + 130.f);
		if (bBrake && !bBraking && !bBackwards)
		{
			bBraking = true;
			if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
			{
				House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Car_Stop.Car_Stop")), GetActorLocation(), 0.5f, 3500.f);
			}
		}
		if (bBackwards)
		{
			// He waits until she is out of the way.
			bBraking = false;
			Speed = FMath::Clamp(Speed + (bBrake ? -Braking : 170.f) * DeltaSeconds, 0.f, Reverse);
		}
		else if (bBraking)
		{
			Speed = FMath::Max(0.f, Speed - Braking * DeltaSeconds);
		}
		const float Move = FMath::Min(Speed * DeltaSeconds, Left);
		SetActorLocation(GetActorLocation() + (Destination - GetActorLocation()).GetSafeNormal2D() * Move);
		for (UStaticMeshComponent* Wheel : Wheels)
		{
			Wheel->AddLocalRotation(FRotator(0.f, 0.f, FMath::RadiansToDegrees(Move / WheelRadius) * (bBackwards ? -1.f : 1.f)));
		}
		Gravel->SetVolumeMultiplier(FMath::Max(0.01f, 0.9f * Speed / Cruise));
		Engine->SetPitchMultiplier(FMath::Lerp(0.8f, 1.5f, Speed / Cruise));
		if ((Speed <= 5.f && !bBackwards) || Left < 1.f)
		{
			bDriving = false;
			bStopped = true;
			Gravel->FadeOut(0.3f, 0.f);
			Engine->SetPitchMultiplier(0.8f);
			StopSiren();
		}
	}

	const float Target = bDoorsOpen ? 1.f : 0.f;
	if (DoorAmount != Target)
	{
		DoorAmount = FMath::FInterpConstantTo(DoorAmount, Target, DeltaSeconds, 2.2f);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		Doors[i]->SetVisibility(DoorAmount > 0.f);
		Holes[i]->SetVisibility(DoorAmount > 0.f);
		Doors[i]->SetRelativeRotation(FRotator(0.f, (i == 0 ? 1.f : -1.f) * 62.f * FMath::SmoothStep(0.f, 1.f, DoorAmount), 0.f));
	}
}
