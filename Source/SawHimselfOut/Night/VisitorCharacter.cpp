#include "Night/VisitorCharacter.h"

#include "AIController.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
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
	constexpr float LightReach = 850.f;		// How far his own flashlight shows her.
	constexpr float LightHalfAngle = 19.f;

	/** The way a burglar would go from the kitchen window. Plan metres, turned into cm: X is north, Y is east. */
	const FVector BurglarRoute[] = {FVector(790.0, 150.0, 90.0), FVector(560.0, 430.0, 90.0), FVector(440.0, 140.0, 90.0), FVector(260.0, 275.0, 90.0), FVector(130.0, 575.0, 90.0),
		FVector(240.0, 940.0, 90.0), FVector(340.0, 740.0, 90.0), FVector(590.0, 575.0, 90.0), FVector(520.0, 790.0, 90.0), FVector(750.0, 860.0, 90.0)};
}

AVisitorCharacter::AVisitorCharacter()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SackMesh(TEXT("/Game/Characters/Tom/SK_TomSack.SK_TomSack"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HatMesh(TEXT("/Game/Models/Hat/Hat/StaticMeshes/Hat.Hat"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Felt(TEXT("/Game/Materials/MI_Coat.MI_Coat"));
	Wear(TEXT("/Game/Characters/Tom/SK_TomOutfit.SK_TomOutfit"));
	Sack = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Sack"));
	Sack->SetupAttachment(GetMesh());
	Sack->SetSkeletalMeshAsset(SackMesh.Object);
	Sack->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Hat->SetStaticMesh(HatMesh.Object);
	// All of it, ribbon too: anything with a shine turns white in a flashlight this close.
	for (int32 Slot = 0; Slot < Hat->GetNumMaterials(); ++Slot)
	{
		Hat->SetMaterial(Slot, Felt.Object);
	}
	PutOnHead(Hat, FVector(0.0, 1.0, 13.0));
	VoiceVolume = 1.9f;
	VoiceReach = 900.f;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Beam(TEXT("/Game/Materials/M_FlashlightBeam.M_FlashlightBeam"));
	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(RootComponent);
	Flashlight->SetRelativeLocation(FVector(36.f, 24.f, 22.f));
	Flashlight->SetIntensityUnits(ELightUnits::Candelas);
	Flashlight->SetIntensity(34.f);
	Flashlight->SetInnerConeAngle(12.f);
	Flashlight->SetOuterConeAngle(20.f);
	Flashlight->SetAttenuationRadius(1500.f);
	Flashlight->SetLightColor(FLinearColor(1.f, 0.86f, 0.62f));
	Flashlight->SetVolumetricScatteringIntensity(1.4f);
	Flashlight->SetLightFunctionMaterial(Beam.Object);
	Flashlight->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> BreathSound(TEXT("/Game/Audio/Tom_Breath.Tom_Breath"));
	Breath = CreateDefaultSubobject<UAudioComponent>(TEXT("Breath"));
	Breath->SetupAttachment(GetMesh(), TEXT("head"));
	Breath->SetSound(BreathSound.Object);
	Breath->SetVolumeMultiplier(1.7f);
	Breath->bAutoActivate = false;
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

AEllenCharacter* AVisitorCharacter::FindEllen() const
{
	return Cast<AEllenCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void AVisitorCharacter::BeginHunt(float Listen, const FVector& LookFirst)
{
	bBurglar = false;
	Flashlight->SetVisibility(false);
	StandStill();
	Face(nullptr);
	Breath->Play(FMath::FRandRange(0.f, 6.f));
	if (Listen > 0.f)
	{
		EnterState(EVisitorState::Waiting);
		ListenSeconds = Listen;
		NoiseAt = LookFirst;
		return;
	}
	EnterState(EVisitorState::Searching);
}

void AVisitorCharacter::BeginBurglary()
{
	bBurglar = true;
	RouteStop = 0;
	SearchSpeed = 85.f;
	InvestigateSpeed = 135.f;
	NoticeSeconds = 1.1f;
	Flashlight->SetVisibility(true);
	Face(nullptr);
	Breath->SetVolumeMultiplier(1.1f);
	Breath->Play(FMath::FRandRange(0.f, 6.f));
	EnterState(EVisitorState::Searching);
}

void AVisitorCharacter::EndHunt()
{
	EnterState(EVisitorState::Waiting);
}

void AVisitorCharacter::Leave()
{
	Breath->FadeOut(0.6f, 0.f);
	Flashlight->SetVisibility(false);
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
		// A burglar would run. He has no reason to.
		Movement->MaxWalkSpeed = bBurglar ? 150.f : ChaseSpeed;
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
	if (bBurglar)
	{
		GoTo(BurglarRoute[RouteStop++ % UE_ARRAY_COUNT(BurglarRoute)]);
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
	if (State == EVisitorState::Waiting && ListenSeconds > 0.f && Maker != this && FVector::Dist(Where, GetActorLocation()) < Radius)
	{
		// He takes his time, but that is where he goes first.
		NoiseAt = Where;
		return;
	}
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

	const float Reach = Ellen->IsLit() || IsInHisLight(Ellen) ? SightLit : Ellen->IsCrouched() ? SightDarkCrouched : SightDark;
	const float HalfAngle = State == EVisitorState::Chasing ? 100.f : SightHalfAngle;
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(GetActorForwardVector() | ToHer.GetSafeNormal2D()));
	return ToHer.Size() <= Reach && Angle <= HalfAngle && HasClearView(Target, Ellen);
}

bool AVisitorCharacter::IsInHisLight(const AEllenCharacter* Ellen) const
{
	if (!Ellen || !Flashlight->IsVisible())
	{
		return false;
	}
	const FVector ToHer = Ellen->GetActorLocation() - Flashlight->GetComponentLocation();
	return ToHer.Size() < LightReach && (ToHer.GetSafeNormal() | Flashlight->GetForwardVector()) > FMath::Cos(FMath::DegreesToRadians(LightHalfAngle))
		&& HasClearView(Ellen->GetPawnViewLocation(), Ellen);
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
	if (Flashlight->IsVisible())
	{
		// Over the floor and the furniture, and now and then up along a wall.
		const float Time = GetWorld()->GetTimeSeconds();
		const FRotator Wanted = GetActorRotation() + FRotator(-13.f + 11.f * FMath::Sin(Time * 0.8f), 24.f * FMath::Sin(Time * 0.55f), 0.f);
		Flashlight->SetWorldRotation(FMath::RInterpTo(Flashlight->GetComponentRotation(), Wanted, DeltaSeconds, 4.f));
	}
	if (!Ellen || State == EVisitorState::Caught)
	{
		return;
	}
	StateSeconds += DeltaSeconds;
	if (State == EVisitorState::Waiting)
	{
		if (ListenSeconds > 0.f && StateSeconds > ListenSeconds)
		{
			ListenSeconds = 0.f;
			Goal = NoiseAt;
			EnterState(EVisitorState::Investigating);
		}
		return;
	}
	if (State == EVisitorState::Leaving)
	{
		const FVector ToHim = GetActorLocation() - Ellen->GetPawnViewLocation();
		const bool bInView = (ToHim.GetSafeNormal() | Ellen->GetControlRotation().Vector()) > 0.6 && HasClearView(Ellen->GetPawnViewLocation(), Ellen);
		if ((!bInView && StateSeconds > (bBurglar ? 0.4f : 2.f)) || StateSeconds > 14.f)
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
			if (bBurglar && State == EVisitorState::Searching && LookSeconds > 1.1f && LookSeconds - DeltaSeconds <= 1.1f)
			{
				if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
				{
					const FString Drawer = FString::Printf(TEXT("Drawer_%d"), DrawersOpened++ % 3 + 1);
					House->PlaySoundAt(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), *Drawer, *Drawer)), GetActorLocation() + GetActorForwardVector() * 40.f, 1.f, 2400.f);
				}
			}
			AddActorWorldRotation(FRotator(0.f, 75.f * FMath::Sin(LookSeconds * 1.6f) * DeltaSeconds * 1.6f, 0.f));
			if (LookSeconds > (bBurglar ? 5.2f : State == EVisitorState::Investigating ? 3.5f : 2.2f))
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
			if (bBurglar)
			{
				// Somebody is in there. He leaves it, for now.
				EnterState(EVisitorState::Searching);
			}
			else if (LockedDoor->ForceLock())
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
