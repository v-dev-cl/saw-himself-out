#include "Night/VisitorCharacter.h"

#include "AIController.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Player/EllenCharacter.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "World/DoorActor.h"
#include "World/HouseSubsystem.h"
#include "World/ReceiverActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogTom, Log, All);

namespace
{
	constexpr float TouchDistance = 85.f;
	constexpr float SightHalfAngle = 62.f;
	constexpr float ForceEvery = 6.f;		// Seconds between attempts on a lock.
	constexpr float KnowsForSeconds = 1.2f; // He keeps track of her this long after losing sight.
	constexpr float BeamReach = 1300.f;		// Past this, a flashlight on him is too weak to feel.
	constexpr float BeamHalfAngle = 17.f;	// The bright part of the beam.
	constexpr float SpotReach = 850.f;
	constexpr float SpotSeconds = 0.9f;
}

AVisitorCharacter::AVisitorCharacter()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SackMesh(TEXT("/Game/Characters/Tom/SK_TomSack.SK_TomSack"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Face(TEXT("/Game/Models/Head_Tom/Head_Tom/StaticMeshes/Head_Tom.Head_Tom"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HatMesh(TEXT("/Game/Models/Hat/Hat/StaticMeshes/Hat.Hat"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Felt(TEXT("/Game/Materials/MI_Coat.MI_Coat"));
	Wear(TEXT("/Game/Characters/Tom/SK_TomOutfit.SK_TomOutfit"));
	Sack = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Sack"));
	Sack->SetupAttachment(GetMesh());
	Sack->SetSkeletalMeshAsset(SackMesh.Object);
	Sack->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Head->SetStaticMesh(Face.Object);
	PutOnHead(Head, FVector::ZeroVector);
	Hat->SetStaticMesh(HatMesh.Object);
	Hat->SetMaterial(0, Felt.Object);

	static ConstructorHelpers::FObjectFinder<USoundBase> BreathSound(TEXT("/Game/Audio/Tom_Breath.Tom_Breath"));
	Breath = CreateDefaultSubobject<UAudioComponent>(TEXT("Breath"));
	Breath->SetupAttachment(GetMesh(), TEXT("head"));
	Breath->SetSound(BreathSound.Object);
	Breath->SetVolumeMultiplier(1.7f);
	Breath->bAutoActivate = false;
	SetMasked(true);
}

void AVisitorCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->OnNoise.AddUObject(this, &AVisitorCharacter::HearNoise);
		Breath->AttenuationSettings = House->GetAttenuation(1200.f);
	}
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("Room")))
		{
			Rooms.Add(It->GetActorLocation());
		}
		else if (It->ActorHasTag(TEXT("Yard")))
		{
			Yard.Add(It->GetActorLocation());
		}
	}
}

void AVisitorCharacter::SetMasked(bool bMasked)
{
	Sack->SetVisibility(bMasked);
	Head->SetVisibility(!bMasked);
	PutOnHead(Hat, bMasked ? FVector(0.0, 1.0, 13.0) : FVector(0.0, 1.5, 12.0), bMasked ? 1.f : 0.96f);
}

void AVisitorCharacter::SetBoots(bool bOn)
{
	const TCHAR* Path = bOn ? TEXT("/Game/Materials/MI_Boots.MI_Boots") : TEXT("/Game/Materials/MI_Socks.MI_Socks");
	Outfit->SetMaterialByName(TEXT("Boots"), LoadObject<UMaterialInterface>(nullptr, Path));
	// Socks on a wooden floor. It is easy to forget he is in the house.
	StepVolume = bOn ? 1.8f : 0.55f;
	StepReach = bOn ? 2200.f : 900.f;
}

AEllenCharacter* AVisitorCharacter::FindEllen() const
{
	return Cast<AEllenCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void AVisitorCharacter::BeginHunt()
{
	SetMasked(true);
	SetBoots(true);
	StandStill();
	Face(nullptr);
	Breath->Play(FMath::FRandRange(0.f, 6.f));
	EnterState(EVisitorState::Searching);
}

void AVisitorCharacter::EndHunt()
{
	EnterState(EVisitorState::Waiting);
}

void AVisitorCharacter::Leave()
{
	Breath->FadeOut(1.f, 0.f);
	EnterState(EVisitorState::Leaving);
}

float AVisitorCharacter::GetSuspicion() const
{
	return FMath::Clamp(FMath::Max(SeenSeconds / NoticeSeconds, BeamFelt / BeamSeconds), 0.f, 1.f);
}

void AVisitorCharacter::EnterState(EVisitorState NewState)
{
	UE_LOG(LogTom, Log, TEXT("%s -> %s after %.1f s at %s, goal %s"), *UEnum::GetValueAsString(State), *UEnum::GetValueAsString(NewState),
		StateSeconds, *GetActorLocation().ToCompactString(), *Goal.ToCompactString());
	State = NewState;
	StateSeconds = LookSeconds = RattleSeconds = RepathSeconds = StuckSeconds = BeamFelt = SpotSeen = 0.f;
	StepVolume = State == EVisitorState::Chasing ? 2.1f : 1.8f;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	switch (State)
	{
	case EVisitorState::Searching:
		Movement->MaxWalkSpeed = SearchSpeed;
		ChooseNextRoom();
		break;
	case EVisitorState::Investigating:
		Movement->MaxWalkSpeed = InvestigateSpeed;
		GoTo(Goal);
		break;
	case EVisitorState::Chasing:
		Movement->MaxWalkSpeed = ChaseSpeed;
		if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
		{
			// So she knows she has been seen, and can run.
			House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Tom_Notice.Tom_Notice")), GetActorLocation() + FVector(0.f, 0.f, 75.f), 1.f, 2500.f);
		}
		break;
	case EVisitorState::Leaving:
	{
		Movement->MaxWalkSpeed = ChaseSpeed;
		// Down the hatch if he is in the house, into the trees if he isn't.
		const FBox2D House(FVector2D(-20.0, -20.0), FVector2D(920.0, 1220.0));
		const FVector Hatch(798.0, 595.0, 90.0), Trees(1350.0, 1400.0, 60.0), OtherTrees(-600.0, 50.0, 60.0);
		const FVector Here = GetActorLocation();
		GoTo(House.IsInside(FVector2D(Here)) ? Hatch : FVector::DistSquared2D(Here, Trees) < FVector::DistSquared2D(Here, OtherTrees) ? Trees : OtherTrees);
		break;
	}
	default:
		if (AAIController* AI = GetAI())
		{
			AI->StopMovement();
		}
		break;
	}
}

void AVisitorCharacter::ChooseNextRoom()
{
	if (Rooms.IsEmpty())
	{
		return;
	}
	const AEllenCharacter* Ellen = FindEllen();
	const FVector Here = GetActorLocation();
	// If she went out, he goes out. An open door is hard to miss.
	const auto Nearest = [Ellen](const TArray<FVector>& Spots)
	{
		double Best = UE_BIG_NUMBER;
		for (const FVector& Spot : Spots)
		{
			Best = FMath::Min(Best, FVector::DistSquared2D(Spot, Ellen->GetActorLocation()));
		}
		return Best;
	};
	const bool bOutside = Ellen && Nearest(Yard) < Nearest(Rooms);
	TArray<FVector> Choices = (bOutside ? Yard : Rooms).FilterByPredicate([&Here](const FVector& Room) { return FVector::DistSquared2D(Room, Here) > FMath::Square(150.f); });
	if (Choices.IsEmpty())
	{
		Choices = Rooms;
	}
	FVector Next = Choices[FMath::RandHelper(Choices.Num())];
	if (Ellen && FMath::FRand() < Instinct)
	{
		const FVector Her = Ellen->GetActorLocation();
		Choices.Sort([&Her](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Her) < FVector::DistSquared2D(B, Her); });
		Next = Choices[0];
	}
	GoTo(Next);
}

void AVisitorCharacter::LeaveFor(const FVector& AwayFrom)
{
	EnterState(EVisitorState::Searching);
	if (!Rooms.IsEmpty())
	{
		TArray<FVector> Choices = Rooms;
		Choices.Sort([&AwayFrom](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, AwayFrom) > FVector::DistSquared2D(B, AwayFrom); });
		GoTo(Choices[0]);
	}
}

void AVisitorCharacter::HearNoise(const FVector& Where, float Radius, const AActor* Maker)
{
	const bool bBusy = State != EVisitorState::Searching && State != EVisitorState::Investigating && State != EVisitorState::AtLockedDoor;
	if (bBusy || Maker == this || FVector::Dist(Where, GetActorLocation()) > Radius)
	{
		return;
	}
	if (const ADoorActor* Door = Cast<ADoorActor>(Maker); Door && FVector::Dist2D(Where, GetActorLocation()) < 160.f)
	{
		return; // The door he is opening himself.
	}
	if (State == EVisitorState::Investigating && FVector::Dist2D(Where, NoiseAt) < 60.f)
	{
		return;
	}
	if (State != EVisitorState::AtLockedDoor)
	{
		Goal = NoiseAt = Where;
		Playing = const_cast<AReceiverActor*>(Cast<AReceiverActor>(Maker));
		EnterState(EVisitorState::Investigating);
	}
}

bool AVisitorCharacter::CanSee(const AEllenCharacter* Ellen) const
{
	if (!Ellen)
	{
		return false;
	}
	const FVector Target = Ellen->GetPawnViewLocation();
	const FVector ToHer = Target - GetEyes();

	const float Reach = Ellen->IsLit() ? SightLit : Ellen->IsCrouched() ? SightDarkCrouched : SightDark;
	const float HalfAngle = State == EVisitorState::Chasing ? 100.f : SightHalfAngle;
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(GetActorForwardVector() | ToHer.GetSafeNormal2D()));
	return ToHer.Size() <= Reach && Angle <= HalfAngle && HasClearView(Target, Ellen);
}

bool AVisitorCharacter::CanTouch(const AEllenCharacter* Ellen) const
{
	if (FVector::Dist2D(Ellen->GetActorLocation(), GetActorLocation()) > TouchDistance)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VisitorTouch), /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(Ellen);
	return !GetWorld()->LineTraceTestByChannel(GetActorLocation() + FVector(0, 0, 40.f), Ellen->GetPawnViewLocation(), ECC_Visibility, Params);
}

void AVisitorCharacter::OnLockedDoor(ADoorActor* Door)
{
	const bool bLooking = State == EVisitorState::Searching || State == EVisitorState::Investigating || State == EVisitorState::Chasing;
	if (bLooking)
	{
		LockedDoor = Door;
		EnterState(EVisitorState::AtLockedDoor);
	}
}

bool AVisitorCharacter::IsInBeam(const AEllenCharacter* Ellen) const
{
	if (!Ellen || !Ellen->IsFlashlightOn())
	{
		return false;
	}
	const FVector Hand = Ellen->GetBeamStart(), Aim = Ellen->GetBeamDirection();
	// Head, chest and knees. A doorway or the sofa can hide some of him.
	for (const float Height : {70.f, 25.f, -40.f})
	{
		const FVector Part = GetActorLocation() + FVector(0.f, 0.f, Height);
		const FVector ToHim = Part - Hand;
		if (ToHim.Size() > BeamReach || (ToHim.GetSafeNormal() | Aim) < FMath::Cos(FMath::DegreesToRadians(BeamHalfAngle)))
		{
			continue;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VisitorBeam), /*bTraceComplex=*/false, this);
		Params.AddIgnoredActor(Ellen);
		if (!GetWorld()->LineTraceTestByChannel(Hand, Part, ECC_Visibility, Params))
		{
			return true;
		}
	}
	return false;
}

bool AVisitorCharacter::SeesSpotOf(const AEllenCharacter* Ellen) const
{
	if (!Ellen->IsFlashlightOn())
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VisitorSpot), /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(Ellen);
	const FVector Hand = Ellen->GetBeamStart();
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Hand, Hand + Ellen->GetBeamDirection() * SpotReach, ECC_Visibility, Params))
	{
		return false;
	}
	const FVector Spot = Hit.ImpactPoint + Hit.ImpactNormal * 6.0;
	const FVector ToSpot = Spot - GetEyes();
	return ToSpot.Size() < SpotReach && (ToSpot.GetSafeNormal2D() | GetActorForwardVector()) > FMath::Cos(FMath::DegreesToRadians(SightHalfAngle))
		&& HasClearView(Spot, Ellen);
}

void AVisitorCharacter::UpdateSenses(const AEllenCharacter* Ellen, float DeltaSeconds)
{
	if (CanSee(Ellen))
	{
		LastSeen = Ellen->GetActorLocation();
		SeenSeconds += DeltaSeconds;
		UnseenSeconds = 0.f;
	}
	else
	{
		SeenSeconds = FMath::Max(0.f, SeenSeconds - DeltaSeconds * 0.5f);
		UnseenSeconds += DeltaSeconds;
	}
	if (State == EVisitorState::Chasing)
	{
		return;
	}
	// Once he has turned to look for her, he doesn't need to think about it.
	if (SeenSeconds >= (State == EVisitorState::Turning ? 0.2f : NoticeSeconds))
	{
		EnterState(EVisitorState::Chasing);
		return;
	}
	if (State == EVisitorState::Turning || State == EVisitorState::AtLockedDoor)
	{
		return;
	}
	BeamFelt = IsInBeam(Ellen) ? BeamFelt + DeltaSeconds : FMath::Max(0.f, BeamFelt - DeltaSeconds);
	SpotSeen = SeesSpotOf(Ellen) ? SpotSeen + DeltaSeconds : FMath::Max(0.f, SpotSeen - DeltaSeconds * 0.5f);
	if (BeamFelt >= BeamSeconds || SpotSeen >= SpotSeconds)
	{
		LitFrom = Ellen->GetActorLocation();
		EnterState(EVisitorState::Turning);
	}
}

void AVisitorCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AEllenCharacter* Ellen = FindEllen();
	if (!Ellen || State == EVisitorState::Waiting || State == EVisitorState::Caught)
	{
		return;
	}
	StateSeconds += DeltaSeconds;
	if (State == EVisitorState::Leaving)
	{
		const FVector ToHim = GetActorLocation() - Ellen->GetPawnViewLocation();
		const bool bInView = (ToHim.GetSafeNormal() | Ellen->GetControlRotation().Vector()) > 0.6 && HasClearView(Ellen->GetPawnViewLocation(), Ellen);
		if ((!bInView && StateSeconds > 2.f) || StateSeconds > 14.f)
		{
			Destroy();
		}
		return;
	}

	if (CanTouch(Ellen))
	{
		EnterState(EVisitorState::Caught);
		OnCaught.Broadcast();
		return;
	}

	UpdateSenses(Ellen, DeltaSeconds);

	// Something he can't walk round, such as a door edge: pick another way after a moment.
	if (State != EVisitorState::AtLockedDoor && State != EVisitorState::Turning && LookSeconds == 0.f)
	{
		StuckSeconds = FVector::DistSquared2D(StuckAt, GetActorLocation()) > FMath::Square(25.f) ? 0.f : StuckSeconds + DeltaSeconds;
		if (StuckSeconds == 0.f)
		{
			StuckAt = GetActorLocation();
		}
		else if (StuckSeconds > 2.5f)
		{
			EnterState(EVisitorState::Searching);
			return;
		}
	}

	switch (State)
	{
	case EVisitorState::Searching:
	case EVisitorState::Investigating:
		if (HasArrived())
		{
			// Stands and slowly turns his head to the whole room.
			LookSeconds += DeltaSeconds;
			if (Playing.IsValid() && LookSeconds > 1.4f && FVector::Dist2D(Playing->GetActorLocation(), GetActorLocation()) < 220.f)
			{
				// He likes it quiet.
				Playing->SetOn(false);
				Playing = nullptr;
			}
			AddActorWorldRotation(FRotator(0.f, 75.f * FMath::Sin(LookSeconds * 1.6f) * DeltaSeconds * 1.6f, 0.f));
			if (LookSeconds > (State == EVisitorState::Investigating ? 3.5f : 2.2f))
			{
				EnterState(EVisitorState::Searching);
			}
		}
		else
		{
			LookSeconds = 0.f;
		}
		break;

	case EVisitorState::Turning:
		// He goes still first. That is her chance to put the light out.
		if (StateSeconds > 0.4f)
		{
			const FRotator Wanted(0.f, (LitFrom - GetActorLocation()).Rotation().Yaw, 0.f);
			SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Wanted, DeltaSeconds, 280.f));
		}
		if (Ellen->IsFlashlightOn())
		{
			LitFrom = Ellen->GetActorLocation();
		}
		if (StateSeconds > 1.7f)
		{
			// Nobody in sight. He goes to where the light was.
			Goal = LitFrom;
			EnterState(EVisitorState::Investigating);
		}
		break;

	case EVisitorState::Chasing:
		RepathSeconds -= DeltaSeconds;
		if (UnseenSeconds < KnowsForSeconds)
		{
			LastSeen = Ellen->GetActorLocation();
		}
		if (RepathSeconds <= 0.f)
		{
			RepathSeconds = 0.2f;
			GoTo(LastSeen);
		}
		if (UnseenSeconds > KnowsForSeconds && HasArrived())
		{
			Goal = LastSeen;
			EnterState(EVisitorState::Investigating);
		}
		break;

	case EVisitorState::AtLockedDoor:
		if (!LockedDoor.IsValid() || !LockedDoor->IsLocked())
		{
			Goal = Ellen->GetActorLocation();
			EnterState(EVisitorState::Investigating);
			break;
		}
		RattleSeconds -= DeltaSeconds;
		if (RattleSeconds <= 0.f)
		{
			RattleSeconds = 1.9f;
			LockedDoor->Rattle();
		}
		if (StateSeconds > ForceEvery)
		{
			if (LockedDoor->ForceLock())
			{
				Goal = Ellen->GetActorLocation();
				EnterState(EVisitorState::Investigating);
			}
			else
			{
				LeaveFor(GetActorLocation());
			}
		}
		break;

	default:
		break;
	}
}
