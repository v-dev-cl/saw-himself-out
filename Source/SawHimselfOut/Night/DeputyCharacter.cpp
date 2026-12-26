#include "Night/DeputyCharacter.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Night/TalkingHeadComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/DoorActor.h"

ADeputyCharacter::ADeputyCharacter()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Ruiz(TEXT("/Game/Characters/Talk_Ruiz/Talk_Ruiz/SkeletalMeshes/Talk_Ruiz.Talk_Ruiz"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HatMesh(TEXT("/Game/Models/DeputyHat/DeputyHat/StaticMeshes/DeputyHat.DeputyHat"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Beam(TEXT("/Game/Materials/M_FlashlightBeam.M_FlashlightBeam"));
	Wear(TEXT("/Game/Characters/Deputy/SK_DeputyOutfit.SK_DeputyOutfit"));
	Talking = CreateDefaultSubobject<UTalkingHeadComponent>(TEXT("Talking"));
	Talking->SetupAttachment(GetMesh(), TEXT("head"));
	Talking->SetSkeletalMeshAsset(Ruiz.Object);
	PutOnHead(Talking, FVector::ZeroVector);
	Hat->SetStaticMesh(HatMesh.Object);
	PutOnHead(Hat, FVector(0.0, 1.5, 11.5), 0.92f);
	StepVolume = 1.2f;
	StepReach = 1800.f;
	VoiceReach = 2600.f;

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(RootComponent);
	Flashlight->SetRelativeLocation(FVector(30.f, 36.f, -6.f)); // In his hand, beside the belly.
	Flashlight->SetIntensityUnits(ELightUnits::Candelas);
	Flashlight->SetIntensity(70.f);
	Flashlight->SetInnerConeAngle(15.f);
	Flashlight->SetOuterConeAngle(21.f);
	Flashlight->SetAttenuationRadius(2600.f);
	Flashlight->SetLightColor(FLinearColor(0.92f, 0.96f, 1.f));
	Flashlight->SetVolumetricScatteringIntensity(1.6f);
	Flashlight->SetLightFunctionMaterial(Beam.Object);
}

void ADeputyCharacter::BeginPlay()
{
	Super::BeginPlay();
	Talking->Learn(TEXT("Ruiz"));
}

void ADeputyCharacter::SetIsRuiz(bool bIsRuiz)
{
	if (!bIsRuiz)
	{
		Talking->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Talk_Deputy/Talk_Deputy/SkeletalMeshes/Talk_Deputy.Talk_Deputy")));
		Talking->Learn(TEXT("Deputy"));
		// Not quite as many years on the job.
		Outfit->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Deputy/SK_PartnerOutfit.SK_PartnerOutfit")));
	}
}

void ADeputyCharacter::Say(const FString& Line, USoundBase* Voice)
{
	Talking->Say(Line);
	Super::Say(Line, Voice);
}

void ADeputyCharacter::SetFlashlight(bool bOn)
{
	Flashlight->SetVisibility(bOn);
}

void ADeputyCharacter::OnLockedDoor(ADoorActor* Door)
{
	StandStill();
	OnFoundLockedDoor.Broadcast(Door);
}

void ADeputyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Time = GetWorld()->GetTimeSeconds() + GetUniqueID() % 10;
	FRotator Wanted = GetActorRotation() + FRotator(-6.f + 4.f * FMath::Sin(Time * 0.9f), 26.f * FMath::Sin(Time * 0.7f), 0.f);
	if (const AActor* Who = LookingFor.Get())
	{
		// At her feet, not in her eyes.
		Wanted = (Who->GetActorLocation() - FVector(0.f, 0.f, 55.f) - Flashlight->GetComponentLocation()).Rotation();
	}
	Aim = FMath::RInterpTo(Aim, Wanted, DeltaSeconds, 5.f);
	Flashlight->SetWorldRotation(Aim);
}
