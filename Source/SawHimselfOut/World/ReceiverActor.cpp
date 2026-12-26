#include "World/ReceiverActor.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "World/HouseSubsystem.h"
#include "World/LampActor.h"

#define LOCTEXT_NAMESPACE "Receiver"

AReceiverActor::AReceiverActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);

	Screen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Screen"));
	Screen->SetupAttachment(Body);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);
	Screen->SetVisibility(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Body);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetLightColor(FLinearColor(0.62f, 0.78f, 1.f));
	Glow->SetAttenuationRadius(600.f);
	Glow->SetSourceRadius(12.f);
	Glow->SetVisibility(false);

	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->SetupAttachment(Body);
	Audio->bAutoActivate = false;
}

void AReceiverActor::BeginPlay()
{
	Super::BeginPlay();
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->OnPowerChanged.AddWeakLambda(this, [this](bool) { Refresh(); });
		Audio->AttenuationSettings = House->GetAttenuation(1500.f);
	}
	Audio->SetSound(Sound);
	Refresh();
}

bool AReceiverActor::IsPlaying() const
{
	const UHouseSubsystem* House = UHouseSubsystem::Get(this);
	return bOn && (!bNeedsPower || !House || House->HasPower());
}

void AReceiverActor::SetOn(bool bNewOn)
{
	bOn = bNewOn;
	Refresh();
}

void AReceiverActor::Refresh()
{
	const bool bPlaying = IsPlaying();
	Screen->SetVisibility(bPlaying);
	Glow->SetVisibility(bPlaying && GlowStrength > 0.f);
	NoiseIn = 0.f;
	if (bPlaying != Audio->IsPlaying())
	{
		bPlaying ? Audio->Play() : Audio->Stop();
	}
}

void AReceiverActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsPlaying())
	{
		return;
	}
	const float Time = GetWorld()->GetTimeSeconds();
	Glow->SetIntensity(GlowStrength * (1.f + 0.35f * FMath::PerlinNoise1D(Time * 11.f) + 0.25f * FMath::PerlinNoise1D(Time * 3.f)));
	NoiseIn -= DeltaSeconds;
	if (NoiseIn <= 0.f)
	{
		NoiseIn = 2.f;
		if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
		{
			House->MakeNoise(GetActorLocation(), NoiseRadius, this);
		}
	}
}

FText AReceiverActor::GetInteractionPrompt_Implementation(const APawn* User) const
{
	return bOn ? LOCTEXT("TurnOff", "Turn off") : LOCTEXT("TurnOn", "Turn on");
}

void AReceiverActor::Interact_Implementation(APawn* User)
{
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Switch.Switch")), GetActorLocation(), 0.6f, 600.f, 0.7f);
	}
	if (bNeedsPower && ALampActor::IsPowerOut(this, User))
	{
		return;
	}
	SetOn(!bOn);
}

#undef LOCTEXT_NAMESPACE
