#include "World/BatteryPickup.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Player/EllenCharacter.h"
#include "Sound/SoundBase.h"
#include "UI/ChapterHUD.h"
#include "World/HouseSubsystem.h"

#define LOCTEXT_NAMESPACE "Batteries"

ABatteryPickup::ABatteryPickup()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	AimBox = CreateDefaultSubobject<UBoxComponent>(TEXT("AimBox"));
	AimBox->SetupAttachment(Body);
	AimBox->SetRelativeLocation(FVector(0.f, 0.f, 3.f));
	AimBox->SetBoxExtent(FVector(8.f, 8.f, 6.f));
	AimBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AimBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	AimBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	AimBox->SetCanEverAffectNavigation(false);
}

FText ABatteryPickup::GetInteractionPrompt_Implementation(const APawn* User) const
{
	return LOCTEXT("Take", "Take batteries");
}

void ABatteryPickup::Interact_Implementation(APawn* User)
{
	AEllenCharacter* Ellen = Cast<AEllenCharacter>(User);
	if (!Ellen)
	{
		return;
	}
	if (Ellen->GetBattery() > 0.95f)
	{
		AChapterHUD::ShowThought(User, LOCTEXT("Full", "The ones I have are fine. I know where these are."));
		return;
	}
	Ellen->AddBattery(Charge);
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Battery.Battery")), GetActorLocation(), 0.5f, 400.f);
	}
	Destroy();
}

#undef LOCTEXT_NAMESPACE
