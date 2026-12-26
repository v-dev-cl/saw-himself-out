#include "World/HouseSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "World/LampActor.h"

UHouseSubsystem* UHouseSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return World ? World->GetSubsystem<UHouseSubsystem>() : nullptr;
}

void UHouseSubsystem::SetPower(bool bOn)
{
	if (bPower != bOn)
	{
		bPower = bOn;
		OnPowerChanged.Broadcast(bOn);
	}
}

void UHouseSubsystem::AddLamp(ALampActor* Lamp)
{
	Lamps.AddUnique(Lamp);
}

void UHouseSubsystem::RemoveLamp(ALampActor* Lamp)
{
	Lamps.Remove(Lamp);
}

void UHouseSubsystem::MakeNoise(const FVector& Where, float Radius, const AActor* Maker)
{
	OnNoise.Broadcast(Where, Radius, Maker);
}

USoundAttenuation* UHouseSubsystem::GetAttenuation(float Reach)
{
	TObjectPtr<USoundAttenuation>& Attenuation = Attenuations.FindOrAdd(FMath::RoundToInt32(Reach));
	if (!Attenuation)
	{
		Attenuation = NewObject<USoundAttenuation>(this);
		FSoundAttenuationSettings& Settings = Attenuation->Attenuation;
		Settings.bAttenuate = true;
		Settings.bSpatialize = true;
		Settings.AttenuationShapeExtents = FVector(120.f, 0.f, 0.f);
		Settings.FalloffDistance = Reach;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Settings.bEnableOcclusion = true;
		// Muffled by a wall, but still there: hearing him two rooms away is how she survives.
		Settings.dBAttenuationAtMax = -38.f;
		Settings.OcclusionLowPassFilterFrequency = 1700.f;
		Settings.OcclusionVolumeAttenuation = 0.7f;
	}
	return Attenuation;
}

void UHouseSubsystem::PlaySoundAt(USoundBase* Sound, const FVector& Where, float Volume, float Reach, float Pitch)
{
	if (!Sound)
	{
		return;
	}
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, FRotator::ZeroRotator, Volume, Pitch, 0.f, GetAttenuation(Reach));
}

EGroundKind UHouseSubsystem::GetGroundAt(const FVector& Feet, const AActor* Walker) const
{
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(Footstep), /*bTraceComplex=*/false, Walker);
	GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0.0, 0.0, 30.0), Feet - FVector(0.0, 0.0, 60.0), ECC_Visibility, Params);
	const AActor* Ground = Hit.GetActor();
	if (!Ground || Ground->Tags.IsEmpty())
	{
		return EGroundKind::Wood;
	}
	const FString Name = Ground->Tags[0].ToString();
	if (Name.StartsWith(TEXT("TiledFloor")))
	{
		return EGroundKind::Tile;
	}
	if (Name != TEXT("Ground"))
	{
		return EGroundKind::Wood;
	}
	// The drive and the place for the car, as in Tools/house_layout.py.
	const FBox2D Drive(FVector2D(-7000.0, 400.0), FVector2D(-240.0, 750.0)), CarSpace(FVector2D(-960.0, 750.0), FVector2D(-420.0, 1120.0));
	const FVector2D Here(Feet);
	return Drive.IsInside(Here) || CarSpace.IsInside(Here) ? EGroundKind::Gravel : EGroundKind::Leaves;
}

bool UHouseSubsystem::PlayStep(const TCHAR* Who, const FVector& Feet, float Volume, float Reach, const AActor* Walker)
{
	const EGroundKind Ground = GetGroundAt(Feet, Walker);
	const int32 Count = Ground == EGroundKind::Wood ? 6 : 5;
	LastStep = (LastStep + FMath::RandRange(1, Count - 1)) % Count;
	const bool bHeavy = FCString::Strcmp(Who, TEXT("Tom")) == 0;
	const FString Name = FString::Printf(TEXT("Step_%s_%d"), Ground == EGroundKind::Wood ? Who
		: Ground == EGroundKind::Tile ? TEXT("Tile") : Ground == EGroundKind::Gravel ? TEXT("Gravel") : TEXT("Leaves"), LastStep + 1);
	// One set of outdoor steps serves everyone. A heavier man lands lower and harder.
	const float Pitch = FMath::FRandRange(0.94f, 1.06f) * (bHeavy && Ground != EGroundKind::Wood ? 0.84f : 1.f);
	PlaySoundAt(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), *Name, *Name)), Feet, Volume, Reach, Pitch);

	// Halfway down the hall. She used to jump over it.
	const FVector LoudBoard(520.0, 575.0, 0.0);
	if (Ground != EGroundKind::Wood || FVector::DistSquared2D(Feet, LoudBoard) > FMath::Square(38.0))
	{
		return false;
	}
	const FString Creak = FString::Printf(TEXT("Floor_Creak_%d"), FMath::RandRange(1, 3));
	PlaySoundAt(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), *Creak, *Creak)), Feet, FMath::Max(Volume, 0.35f), Reach, FMath::FRandRange(0.94f, 1.05f));
	return true;
}

bool UHouseSubsystem::IsLitByLamp(const FVector& Point, const AActor* Ignore) const
{
	for (const TWeakObjectPtr<ALampActor>& Lamp : Lamps)
	{
		if (Lamp.IsValid() && Lamp->Illuminates(Point, Ignore))
		{
			return true;
		}
	}
	return false;
}
