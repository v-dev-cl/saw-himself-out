#include "Night/WalkerCharacter.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Night/TalkingHeadComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "World/DoorActor.h"
#include "World/HouseSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogWalker, Log, All);

namespace
{
	constexpr float EyeHeight = 68.f; // Above the middle of the capsule.
}

AWalkerCharacter::AWalkerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(28.f, 90.f);
	// Bodies don't block a view. Furniture does.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	// Unreal's mannequin does the walking, but only the clothes that move with it are drawn.
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> Animation(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	GetMesh()->SetSkeletalMeshAsset(Body.Object);
	GetMesh()->SetAnimInstanceClass(Animation.Class);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetVisibility(false);
	// Off screen too, because his feet make the sound of his steps.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Outfit = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Outfit"));
	Outfit->SetupAttachment(GetMesh());
	Outfit->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const auto MakePart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(GetMesh(), TEXT("head"));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Part;
	};
	Head = MakePart(TEXT("Head"));
	Hat = MakePart(TEXT("Hat"));

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 300.f, 0.f);
	Movement->MaxAcceleration = 700.f;
	Movement->MaxStepHeight = 30.f;
	// The walk only plays while he pushes himself forward. Without this he slides along in a standing pose.
	Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AWalkerCharacter::Wear(const TCHAR* OutfitPath)
{
	const ConstructorHelpers::FObjectFinder<USkeletalMesh> Clothes(OutfitPath);
	Outfit->SetSkeletalMeshAsset(Clothes.Object);
}

void AWalkerCharacter::PutOnHead(USceneComponent* Part, const FVector& Offset, float Scale) const
{
	const USkeletalMesh* Body = GetMesh()->GetSkeletalMeshAsset();
	if (!Body)
	{
		return;
	}
	const FReferenceSkeleton& Bones = Body->GetRefSkeleton();
	const FTransform Bone = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Bones.FindBoneIndex(TEXT("head")));
	// Models and mannequin both look along +Y. The bone itself points somewhere else.
	const FTransform Wanted(FRotator::ZeroRotator, Bone.GetLocation() + FVector(-Offset.X, Offset.Y, Offset.Z), FVector(Scale));
	Part->SetRelativeTransform(Wanted.GetRelativeTransform(Bone));
}

void AWalkerCharacter::BeginPlay()
{
	Super::BeginPlay();
	TArray<USceneComponent*> Worn;
	GetMesh()->GetChildrenComponents(/*bIncludeAllDescendants=*/false, Worn);
	for (USceneComponent* Part : Worn)
	{
		// A head that talks is no piece of clothing. It has its own bone, and follows his.
		if (USkeletalMeshComponent* Clothes = Cast<USkeletalMeshComponent>(Part); Clothes && !Clothes->IsA<UTalkingHeadComponent>())
		{
			Clothes->SetLeaderPoseComponent(GetMesh());
		}
	}
	for (TActorIterator<ADoorActor> It(GetWorld()); It; ++It)
	{
		Doors.Add(*It);
	}
}

AAIController* AWalkerCharacter::GetAI() const
{
	return Cast<AAIController>(GetController());
}

FVector AWalkerCharacter::GetEyes() const
{
	return GetActorLocation() + FVector(0.f, 0.f, EyeHeight);
}

bool AWalkerCharacter::HasClearView(const FVector& Point, const AActor* Ignore) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WalkerSight), /*bTraceComplex=*/false, this);
	Params.AddIgnoredActor(Ignore);
	return !GetWorld()->LineTraceTestByChannel(GetEyes(), Point, ECC_Visibility, Params);
}

void AWalkerCharacter::GoTo(const FVector& Where)
{
	Goal = Where;
	// A sound can come from somewhere he can't stand, such as the bath. He goes as near as he can.
	FNavLocation Nearest;
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (Navigation && Navigation->ProjectPointToNavigation(Where, Nearest, FVector(150.f, 150.f, 120.f)))
	{
		Goal = Nearest.Location;
	}
	if (AAIController* AI = GetAI())
	{
		const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Goal, /*AcceptanceRadius=*/35.f, /*bStopOnOverlap=*/false);
		if (Result == EPathFollowingRequestResult::Failed)
		{
			UE_LOG(LogWalker, Warning, TEXT("%s: no way from %s to %s"), *GetName(), *GetActorLocation().ToCompactString(), *Goal.ToCompactString());
		}
	}
}

void AWalkerCharacter::WalkTo(const FVector& Where, float Speed)
{
	Following = nullptr;
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	GoTo(Where);
}

void AWalkerCharacter::Follow(AActor* Who, float Distance, float Speed)
{
	Following = Who;
	FollowDistance = Distance;
	FollowIn = 0.f;
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	Face(Who);
}

void AWalkerCharacter::Face(AActor* Who)
{
	FacingActor = Who;
	bFacesPoint = false;
}

void AWalkerCharacter::Face(const FVector& Where)
{
	FacingActor = nullptr;
	FacingPoint = Where;
	bFacesPoint = true;
}

void AWalkerCharacter::StandStill()
{
	Following = nullptr;
	Goal = GetActorLocation();
	if (AAIController* AI = GetAI())
	{
		AI->StopMovement();
	}
}

void AWalkerCharacter::Say(const FString& Line, USoundBase* Voice)
{
	UHouseSubsystem* House = UHouseSubsystem::Get(this);
	UGameplayStatics::SpawnSoundAttached(Voice, GetMesh(), TEXT("head"), FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed=*/true,
		VoiceVolume, 1.f, 0.f, House ? House->GetAttenuation(VoiceReach) : nullptr);
}

bool AWalkerCharacter::HasArrived() const
{
	const AAIController* AI = GetAI();
	return FVector::DistSquared2D(GetActorLocation(), Goal) < FMath::Square(80.f)
		|| (AI && AI->GetMoveStatus() == EPathFollowingStatus::Idle);
}

void AWalkerCharacter::HandleDoorAhead()
{
	// He slips past open doors, so they can't trap him. Shut ones stay solid.
	for (const TWeakObjectPtr<ADoorActor>& Door : Doors)
	{
		if (Door.IsValid())
		{
			GetCapsuleComponent()->IgnoreActorWhenMoving(Door.Get(), Door->IsOpen());
		}
	}

	const AAIController* AI = GetAI();
	const UPathFollowingComponent* Path = AI ? AI->GetPathFollowingComponent() : nullptr;
	if (!Path || Path->GetStatus() != EPathFollowingStatus::Moving)
	{
		return;
	}
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 20.f);
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(WalkerDoor), /*bTraceComplex=*/false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Path->GetCurrentDirection().GetSafeNormal2D() * 95.f, ECC_Visibility, Params))
	{
		return;
	}
	ADoorActor* Door = Cast<ADoorActor>(Hit.GetActor());
	if (!Door || Door->IsOpen())
	{
		return;
	}
	if (Door->IsLocked())
	{
		OnLockedDoor(Door);
	}
	else
	{
		Door->SetOpen(true);
	}
}

void AWalkerCharacter::UpdateFootsteps(float DeltaSeconds)
{
	static const FName Feet[] = {TEXT("foot_l"), TEXT("foot_r")};
	SinceStep += DeltaSeconds;
	const bool bWalking = GetVelocity().Size2D() > 20.f;
	for (int32 i = 0; i < 2; ++i)
	{
		// A foot lands at the end of its swing, when it stops moving forward past his body.
		const FVector Foot = GetMesh()->GetSocketLocation(Feet[i]);
		const float Ahead = (Foot - GetActorLocation()) | GetActorForwardVector();
		const bool bSwinging = Ahead > FootAhead[i];
		const bool bLanded = bFootSwinging[i] && !bSwinging && Ahead > 0.f;
		FootAhead[i] = Ahead;
		bFootSwinging[i] = bSwinging;
		if (!bWalking || !bLanded || SinceStep < 0.22f)
		{
			continue;
		}
		SinceStep = 0.f;
		++StepCount;
		if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
		{
			House->PlayStep(TEXT("Tom"), FVector(Foot.X, Foot.Y, GetActorLocation().Z - 85.f), StepVolume, StepReach, this, StepsOverLoudBoard());
		}
	}
}

void AWalkerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateFootsteps(DeltaSeconds);

	if (const AActor* Who = Following.Get())
	{
		FollowIn -= DeltaSeconds;
		const float Away = FVector::Dist2D(Who->GetActorLocation(), GetActorLocation());
		if (Away < FollowDistance)
		{
			if (AAIController* AI = GetAI(); AI && AI->GetMoveStatus() != EPathFollowingStatus::Idle)
			{
				AI->StopMovement();
			}
		}
		else if (FollowIn <= 0.f && Away > FollowDistance + 50.f)
		{
			FollowIn = 0.3f;
			GoTo(Who->GetActorLocation());
		}
	}
	HandleDoorAhead();

	if ((FacingActor.IsValid() || bFacesPoint) && GetVelocity().Size2D() < 10.f)
	{
		const FVector Target = FacingActor.IsValid() ? FacingActor->GetActorLocation() : FacingPoint;
		const FRotator Wanted(0.f, (Target - GetActorLocation()).Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Wanted, DeltaSeconds, 4.f));
	}
}
