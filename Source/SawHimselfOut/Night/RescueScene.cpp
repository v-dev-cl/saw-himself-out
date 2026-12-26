#include "Night/RescueScene.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Night/DeputyCharacter.h"
#include "Player/EllenCharacter.h"
#include "Sound/SoundBase.h"
#include "UI/ChapterHUD.h"
#include "World/DoorActor.h"
#include "World/HouseSubsystem.h"
#include "World/PoliceCarActor.h"

#define LOCTEXT_NAMESPACE "Rescue"

namespace
{
	/** How much lower than standing someone sits in the car, so no head comes out through the roof. */
	constexpr float SeatDrop = 62.f;
	// Plan metres in Tools/house_layout.py, turned into cm: X is north, Y is east.
	const FVector FromTheRoad(-6200.0, 575.0, -40.0);
	const FVector InFrontOfTheHouse(-960.0, 575.0, -40.0);
	const FVector PartnerPath[] = {FVector(-420.0, 330.0, 50.0), FVector(-520.0, -350.0, 50.0), FVector(-420.0, 260.0, 50.0)};
	constexpr float LookAround = 10.f;	// Time to take it in before the picture fades.
	constexpr float Patience = 60.f;	// They always find her in the end.
	constexpr float WalkSpeed = 210.f;
}

ARescueScene::ARescueScene()
{
	PrimaryActorTick.bCanEverTick = true;
}

AEllenCharacter* ARescueScene::GetEllen() const
{
	return Cast<AEllenCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void ARescueScene::BeginPlay()
{
	Super::BeginPlay();
	Car = GetWorld()->SpawnActor<APoliceCarActor>(FromTheRoad, FRotator(0.f, -90.f, 0.f));
	Car->DriveTo(InFrontOfTheHouse);
}

void ARescueScene::Enter(EStage NewStage)
{
	Stage = NewStage;
	Seconds = 0.f;
	LinesSaid = 0;
}

void ARescueScene::LineAt(int32 Index, float At, const FText& Speaker, const FText& Text)
{
	if (LinesSaid == Index && Seconds >= At)
	{
		++LinesSaid;
		AChapterHUD::ShowLine(GetEllen(), Speaker, Text);
	}
}

ADeputyCharacter* ARescueScene::GetOut(bool bDriver)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Seat = Car->GetSeat(bDriver) + FVector(0.f, 0.f, 90.f - SeatDrop);
	const FRotator Out(0.f, (Car->GetBesideDoor(bDriver) - Car->GetSeat(bDriver)).Rotation().Yaw, 0.f);
	ADeputyCharacter* Deputy = GetWorld()->SpawnActor<ADeputyCharacter>(Seat, Out, Params);
	Deputy->SetIsRuiz(bDriver);
	Deputy->SetActorEnableCollision(false);
	Deputy->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Deputy->OnFoundLockedDoor.AddUObject(this, &ARescueScene::OnLockedDoor);
	return Deputy;
}

bool ARescueScene::IsWithHer(const ADeputyCharacter* Deputy) const
{
	const AEllenCharacter* Ellen = GetEllen();
	return Deputy && Ellen && FVector::Dist2D(Deputy->GetActorLocation(), Ellen->GetActorLocation()) < 260.0 && Deputy->HasClearView(Ellen->GetPawnViewLocation(), Ellen);
}

void ARescueScene::OnLockedDoor(ADoorActor* Door)
{
	if (Locked.Get() == Door)
	{
		return;
	}
	Locked = Door;
	LockedSeconds = 0.f;
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Knock_Slow.Knock_Slow")), Door->GetActorLocation() + FVector(0.f, 0.f, 110.f), 0.9f, 1600.f, 1.15f);
	}
	AChapterHUD::ShowLine(GetEllen(), LOCTEXT("Ruiz", "RUIZ"), LOCTEXT("OpenUp", "Ma'am? Sheriff's department. It's all right. You can open the door."));
}

void ARescueScene::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Seconds += DeltaSeconds;
	AEllenCharacter* Ellen = GetEllen();
	if (!Ellen || !Car)
	{
		return;
	}
	const FText RuizName = LOCTEXT("Ruiz", "RUIZ"), EllenName = LOCTEXT("Ellen", "ELLEN");

	switch (Stage)
	{
	case EStage::Driving:
		LineAt(0, 1.6f, FText::GetEmpty(), LOCTEXT("Lights", "Blue lights. In the trees. They're here."));
		if (Car->HasStopped())
		{
			Enter(EStage::GettingOut);
		}
		break;

	case EStage::GettingOut:
	{
		if (Seconds > 0.7f && !Ruiz)
		{
			Car->SetDoorsOpen(true);
			Ruiz = GetOut(true);
			Partner = GetOut(false);
		}
		// They slide out of the dark inside of the car, then stand and walk like anyone else.
		const float Out = FMath::SmoothStep(0.f, 1.f, (Seconds - 1.f) / 0.9f);
		for (const bool bDriver : {true, false})
		{
			if (ADeputyCharacter* Deputy = GetDeputy(bDriver))
			{
				const FVector Where = FMath::Lerp(Car->GetSeat(bDriver), Car->GetBesideDoor(bDriver), Out);
				Deputy->SetActorLocation(FVector(Where.X, Where.Y, Where.Z + 90.f - SeatDrop * (1.f - Out)));
			}
		}
		if (Seconds > 2.f)
		{
			for (ADeputyCharacter* Deputy : {Ruiz.Get(), Partner.Get()})
			{
				Deputy->SetActorEnableCollision(true);
				Deputy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
			if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
			{
				House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Police_Radio.Police_Radio")), Car->GetActorLocation() + FVector(0.f, 0.f, 90.f), 0.8f, 2200.f);
			}
			Enter(EStage::Looking);
		}
		break;
	}

	case EStage::Looking:
	{
		LineAt(0, 0.6f, RuizName, LOCTEXT("Shout", "Sheriff's department! Ellen Pruitt?"));
		LineAt(1, 13.f, RuizName, LOCTEXT("Shout2", "Ellen? It's the police! Come on out, you're safe!"));
		if (Seconds > 5.f && Seconds - DeltaSeconds <= 5.f)
		{
			Car->SetDoorsOpen(false);
		}
		WalkAgainIn -= DeltaSeconds;
		if (Locked.IsValid() && Locked->IsLocked())
		{
			LockedSeconds += DeltaSeconds;
			if (LockedSeconds > 9.f)
			{
				AChapterHUD::ShowLine(Ellen, RuizName, LOCTEXT("ComingIn", "All right, ma'am. I'm coming in."));
				Locked->SetLocked(false);
				Locked->SetOpen(true);
			}
		}
		else if (WalkAgainIn <= 0.f && !IsWithHer(Ruiz))
		{
			WalkAgainIn = 0.8f;
			Ruiz->WalkTo(Ellen->GetActorLocation(), WalkSpeed);
		}
		if (Partner->HasArrived() && PartnerStop < UE_ARRAY_COUNT(PartnerPath))
		{
			Partner->WalkTo(PartnerPath[PartnerStop++], WalkSpeed * 0.8f);
		}
		if (IsWithHer(Ruiz) || IsWithHer(Partner) || Seconds > Patience)
		{
			Enter(EStage::Found);
			// Close enough to talk, and no closer.
			Ruiz->Follow(Ellen, 175.f, WalkSpeed);
			Partner->Follow(Ellen, 330.f, WalkSpeed);
			Ruiz->SetLookingFor(Ellen);
		}
		break;
	}

	case EStage::Found:
		LineAt(0, 0.3f, RuizName, LOCTEXT("GotYou", "Hey. Hey, it's all right. You're Ellen?"));
		LineAt(1, 3.3f, EllenName, LOCTEXT("Under", "He was under the house. The whole time, he was under the house."));
		LineAt(2, 7.0f, RuizName, LOCTEXT("Stay", "Stay with me. Don't go back in there."));
		if (Seconds > LookAround)
		{
			Enter(EStage::Over);
		}
		break;

	case EStage::Over:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
