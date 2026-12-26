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

void ARescueScene::LineAt(int32 Index, float At, const FText& Speaker, const FText& Text, ADeputyCharacter* Who)
{
	if (LinesSaid == Index && Seconds >= At)
	{
		++LinesSaid;
		AChapterHUD::ShowLine(GetEllen(), Speaker, Text, 0.f, Who);
	}
}

void ARescueScene::MakeItAVisit()
{
	bVisit = true;
	Car->ComeQuietly();
}

bool ARescueScene::IsHeOutOfTheHouse() const
{
	return !Ruiz || Ruiz->GetActorLocation().X < -60.0;
}

void ARescueScene::SendAway()
{
	Ruiz->Face(nullptr);
	Ruiz->SetLookingFor(nullptr);
	Ruiz->WalkTo(Car->GetBesideDoor(true), 185.f);
	Enter(EStage::WalkingAway);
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
	AChapterHUD::ShowLine(GetEllen(), LOCTEXT("Ruiz", "RUIZ"), LOCTEXT("6.04", "Ellen, it's Ruiz. It's all right. You can open the door."), 0.f, Ruiz);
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
		LineAt(0, 1.6f, FText::GetEmpty(), bVisit ? LOCTEXT("2.20", "Blue lights. In the trees.") : LOCTEXT("6.01", "Blue lights. Oh, thank God."));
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
			if (!bVisit)
			{
				Partner = GetOut(false);
			}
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
				if (Deputy)
				{
					Deputy->SetActorEnableCollision(true);
					Deputy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
				}
			}
			if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
			{
				House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Police_Radio.Police_Radio")), Car->GetActorLocation() + FVector(0.f, 0.f, 90.f), 0.8f, 2200.f);
			}
			Enter(bVisit ? EStage::Visiting : EStage::Looking);
		}
		break;
	}

	case EStage::Looking:
	{
		LineAt(0, 0.6f, RuizName, LOCTEXT("6.02", "Ellen! It's Ruiz! Where are you?"), Ruiz);
		LineAt(1, 7.5f, LOCTEXT("Deputy", "DEPUTY"), LOCTEXT("6.10", "Back yard's clear!"), Partner);
		LineAt(2, 14.f, RuizName, LOCTEXT("6.03", "Ellen? You can come out! You're safe!"), Ruiz);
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
				AChapterHUD::ShowLine(Ellen, RuizName, LOCTEXT("6.05", "Okay. I'm coming in."), 0.f, Ruiz);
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
		LineAt(0, 0.4f, RuizName, LOCTEXT("6.06", "Hey. Hey, I've got you."), Ruiz);
		LineAt(1, 3.2f, EllenName, LOCTEXT("6.07", "He was here. He was here the whole time."));
		LineAt(2, 6.8f, RuizName, LOCTEXT("6.08", "I know. Don't look back. Just walk with me."), Ruiz);
		if (Seconds > LookAround)
		{
			Enter(EStage::Over);
		}
		break;

	case EStage::Visiting:
		if (Seconds > 2.5f && Seconds - DeltaSeconds <= 2.5f)
		{
			Car->SetDoorsOpen(false);
		}
		break;

	case EStage::WalkingAway:
		if ((Seconds > 1.f && Ruiz->HasArrived()) || Seconds > 30.f)
		{
			Car->SetDoorsOpen(true);
			Ruiz->SetActorEnableCollision(false);
			Ruiz->StandStill();
			Ruiz->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
			Enter(EStage::GettingIn);
		}
		break;

	case EStage::GettingIn:
		if (Ruiz)
		{
			const float In = FMath::SmoothStep(0.f, 1.f, (Seconds - 0.7f) / 0.9f);
			const FVector Where = FMath::Lerp(Car->GetBesideDoor(true), Car->GetSeat(true), In);
			Ruiz->SetActorLocation(FVector(Where.X, Where.Y, Where.Z + 90.f - SeatDrop * In));
			if (In >= 1.f)
			{
				Ruiz->Destroy();
				Ruiz = nullptr;
				Car->SetDoorsOpen(false);
			}
		}
		else if (Seconds > 2.8f)
		{
			Car->BackOutTo(FromTheRoad);
			Enter(EStage::BackingOut);
		}
		break;

	case EStage::BackingOut:
		if (Car->HasStopped())
		{
			Car->Destroy();
			Car = nullptr;
			Enter(EStage::Gone);
		}
		break;

	case EStage::Over:
	case EStage::Gone:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
