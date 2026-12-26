#include "World/LampActor.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UI/ChapterHUD.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "World/HouseSubsystem.h"

#define LOCTEXT_NAMESPACE "Lamp"

namespace
{
	void PlayClick(const AActor* Actor)
	{
		static const TCHAR* Path = TEXT("/Game/Audio/Switch.Switch");
		if (UHouseSubsystem* House = UHouseSubsystem::Get(Actor))
		{
			House->PlaySoundAt(LoadObject<USoundBase>(nullptr, Path), Actor->GetActorLocation(), 0.5f, 600.f);
			House->MakeNoise(Actor->GetActorLocation(), 200.f, Actor);
		}
	}
}

/** Tells her why nothing happens, so a dead lamp doesn't look like a broken game. */
bool ALampActor::IsPowerOut(const AActor* Asked, const APawn* User)
{
	const UHouseSubsystem* House = UHouseSubsystem::Get(Asked);
	if (!House || House->HasPower())
	{
		return false;
	}
	static int32 Turn = 0;
	const FText Lines[] = {LOCTEXT("Out1", "Nothing. The power's out."), LOCTEXT("Out2", "The whole house is dead."), LOCTEXT("Out3", "It's not the bulb. There's no power.")};
	AChapterHUD::ShowThought(User, Lines[Turn++ % UE_ARRAY_COUNT(Lines)]);
	return true;
}

ALampActor::ALampActor()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	// The light sits inside or beside the shade, which would otherwise black out half the room.
	Body->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Bulb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bulb"));
	Bulb->SetupAttachment(Body);
	Bulb->SetStaticMesh(Sphere.Object);
	Bulb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bulb->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Milky(TEXT("/Game/Materials/MI_trim.MI_trim"));
	DeadBulb = Milky.Object;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Body);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(5.f);
	Light->SetAttenuationRadius(700.f);
	Light->SetSourceRadius(4.f);
}

void ALampActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Refresh();
}

void ALampActor::BeginPlay()
{
	Super::BeginPlay();
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->AddLamp(this);
		House->OnPowerChanged.AddWeakLambda(this, [this](bool) { Refresh(); });
	}
	Refresh();
}

void ALampActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->RemoveLamp(this);
	}
	Super::EndPlay(Reason);
}

void ALampActor::SetSwitchedOn(bool bOn)
{
	bSwitchedOn = bOn;
	Refresh();
}

bool ALampActor::IsShining() const
{
	const UHouseSubsystem* House = UHouseSubsystem::Get(this);
	return bSwitchedOn && (!House || House->HasPower());
}

void ALampActor::Refresh()
{
	const bool bShining = IsShining();
	Light->SetVisibility(bShining);
	Bulb->SetVisibility(bShining);
	// The desk lamp comes with a bulb that glows, power or not.
	const TArray<FName> Slots = Body->GetMaterialSlotNames();
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i].ToString().EndsWith(TEXT("_light")))
		{
			Body->SetMaterial(i, bShining ? nullptr : DeadBulb.Get());
		}
	}
}

bool ALampActor::Illuminates(const FVector& Point, const AActor* Ignore) const
{
	const FVector From = Light->GetComponentLocation();
	// Past two thirds of its reach, a lamp is too dim to give anyone away.
	if (!IsShining() || FVector::Dist(From, Point) > Light->AttenuationRadius * 0.66f)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LampLight), /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(Ignore);
	return !GetWorld()->LineTraceTestByChannel(From, Point, ECC_Visibility, Params);
}

FText ALampActor::GetInteractionPrompt_Implementation(const APawn* User) const
{
	if (!bHasOwnSwitch)
	{
		return FText::GetEmpty();
	}
	return bSwitchedOn ? LOCTEXT("TurnOff", "Turn off") : LOCTEXT("TurnOn", "Turn on");
}

void ALampActor::Interact_Implementation(APawn* User)
{
	PlayClick(this);
	if (!IsPowerOut(this, User))
	{
		SetSwitchedOn(!bSwitchedOn);
	}
}

ALightSwitchActor::ALightSwitchActor()
{
	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	SetRootComponent(Plate);
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	AimBox = CreateDefaultSubobject<UBoxComponent>(TEXT("AimBox"));
	AimBox->SetupAttachment(Plate);
	AimBox->SetRelativeLocation(FVector(0.f, 0.f, 6.f));
	AimBox->SetBoxExtent(FVector(11.f, 3.f, 13.f));
	AimBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AimBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	AimBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	AimBox->SetCanEverAffectNavigation(false);
}

FText ALightSwitchActor::GetInteractionPrompt_Implementation(const APawn* User) const
{
	return LOCTEXT("Switch", "Light switch");
}

void ALightSwitchActor::Interact_Implementation(APawn* User)
{
	PlayClick(this);
	if (ALampActor::IsPowerOut(this, User))
	{
		return;
	}
	for (ALampActor* Lamp : Lamps)
	{
		if (Lamp)
		{
			Lamp->SetSwitchedOn(!Lamp->IsSwitchedOn());
		}
	}
}

#undef LOCTEXT_NAMESPACE
