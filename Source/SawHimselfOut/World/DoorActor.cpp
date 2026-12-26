#include "World/DoorActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "UI/ChapterHUD.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "World/HouseSubsystem.h"

#define LOCTEXT_NAMESPACE "Door"

namespace
{
	// The engine cube is 100 cm on each side.
	constexpr float CubeSize = 100.f;
	constexpr float LeafThickness = 4.5f;
	constexpr float HandleHeight = 98.f;
}

ADoorActor::ADoorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetStaticMesh(Cube.Object);
	// Paths ignore doors. An open leaf leaves too narrow a gap, and would trap Tom in the room.
	Leaf->SetCanEverAffectNavigation(false);

	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(Hinge);
	Handle->SetStaticMesh(Cube.Object);
	Handle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Handle->SetCanEverAffectNavigation(false);
}

void ADoorActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Handle->SetVisibility(!LeafMesh);
	if (LeafMesh)
	{
		Leaf->SetStaticMesh(LeafMesh);
		const FBox Bounds = LeafMesh->GetBoundingBox();
		const FVector Scale(Width / Bounds.GetSize().X, 1.f, Height / Bounds.GetSize().Z);
		Leaf->SetRelativeScale3D(Scale);
		Leaf->SetRelativeLocation(FVector(-Bounds.Min.X * Scale.X, 0.f, -Bounds.Min.Z * Scale.Z));
	}
	else
	{
		Leaf->SetRelativeLocation(FVector(Width / 2.f, 0.f, Height / 2.f));
		Leaf->SetRelativeScale3D(FVector(Width, LeafThickness, Height) / CubeSize);
	}

	Handle->SetRelativeLocation(FVector(Width - 7.f, 0.f, HandleHeight));
	Handle->SetRelativeScale3D(FVector(3.f, LeafThickness + 11.f, 3.f) / CubeSize);
}

FText ADoorActor::GetInteractionPrompt_Implementation(const APawn* User) const
{
	if (!StoryPrompt.IsEmpty())
	{
		return StoryPrompt;
	}
	return bWantsOpen ? LOCTEXT("Close", "Close") : LOCTEXT("Open", "Open");
}

void ADoorActor::SetStoryUse(const FText& Prompt, TFunction<void()> Use)
{
	StoryPrompt = Prompt;
	StoryUse = MoveTemp(Use);
}

void ADoorActor::SetAjar(float Amount)
{
	if (Amount > 0.f)
	{
		SetOpen(true);
	}
	OpenLimit = Amount > 0.f ? Amount : 1.f;
}

void ADoorActor::Interact_Implementation(APawn* User)
{
	if (!StoryPrompt.IsEmpty() && StoryUse)
	{
		// A copy, because it usually replaces itself.
		const TFunction<void()> Now = StoryUse;
		Now();
		return;
	}
	if (bRefuses && !bWantsOpen)
	{
		AChapterHUD::ShowThought(User, RefusalText);
		PlayDoorSound(TEXT("Door_Rattle"), 0.4f, 300.f);
		OnDoorEvent.Broadcast(this, EDoorEvent::Refused);
		return;
	}
	if (bLocked)
	{
		if (!IsInside(User ? User->GetActorLocation() : GetActorLocation()))
		{
			Rattle();
			return;
		}
		SetLocked(false);
	}
	SetOpen(!bWantsOpen);
}

void ADoorActor::SetOpen(bool bOpen)
{
	if (bWantsOpen == bOpen)
	{
		return;
	}
	bWantsOpen = bOpen;
	bLocked = false;
	OpenLimit = 1.f;

	// A moving door passes through people, so nobody gets trapped or shoved in the narrow hall.
	Leaf->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	SetActorTickEnabled(true);

	if (bOpen)
	{
		PlayDoorSound(TEXT("Door_Open"), 0.7f, 500.f);
		OnDoorEvent.Broadcast(this, EDoorEvent::Opened);
	}
}

void ADoorActor::SetRefusal(bool bRefuse, FText Reason)
{
	bRefuses = bRefuse;
	RefusalText = MoveTemp(Reason);
}

FText ADoorActor::GetSecondaryPrompt_Implementation(const APawn* User) const
{
	if (!bHasLock || bWantsOpen || OpenAmount > 0.f || !User || !IsInside(User->GetActorLocation()))
	{
		return FText::GetEmpty();
	}
	return bLocked ? LOCTEXT("Unlock", "Unlock") : LOCTEXT("Lock", "Lock");
}

void ADoorActor::InteractSecondary_Implementation(APawn* User)
{
	SetLocked(!bLocked);
}

void ADoorActor::SetLocked(bool bLock)
{
	if (bHasLock && !bWantsOpen && bLocked != bLock)
	{
		bLocked = bLock;
		PlayDoorSound(TEXT("Lock"), 0.5f, 150.f);
	}
}

void ADoorActor::Rattle()
{
	PlayDoorSound(TEXT("Door_Rattle"), 1.f, 0.f);
}

bool ADoorActor::ForceLock()
{
	if (--LockStrength > 0)
	{
		Rattle();
		return false;
	}
	bHasLock = false;
	PlayDoorSound(TEXT("Door_Break"), 1.f, 0.f);
	OnDoorEvent.Broadcast(this, EDoorEvent::Broken);
	SetOpen(true);
	return true;
}

bool ADoorActor::IsInside(const FVector& Point) const
{
	// The leaf swings into the room, so the room is on the side it turns towards.
	return ((Point - GetActorLocation()) | GetActorRightVector()) * OpenAngle > 0.f;
}

FVector ADoorActor::GetMiddle() const
{
	return GetActorTransform().TransformPosition(FVector(Width / 2.f, 0.f, Height / 2.f));
}

void ADoorActor::PlayDoorSound(const TCHAR* Name, float Volume, float NoiseRadius)
{
	UHouseSubsystem* House = UHouseSubsystem::Get(this);
	if (!House || !HasActorBegunPlay())
	{
		return;
	}
	const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name);
	House->PlaySoundAt(LoadObject<USoundBase>(nullptr, *Path), GetMiddle(), Volume, 1300.f);
	if (NoiseRadius > 0.f)
	{
		House->MakeNoise(GetMiddle(), NoiseRadius, this);
	}
}

void ADoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Target = bWantsOpen ? OpenLimit : 0.f;
	OpenAmount = FMath::FInterpConstantTo(OpenAmount, Target, DeltaSeconds, 1.f / SwingSeconds);
	Hinge->SetRelativeRotation(FRotator(0.f, OpenAngle * FMath::SmoothStep(0.f, 1.f, OpenAmount), 0.f));

	if (OpenAmount == Target)
	{
		Leaf->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		SetActorTickEnabled(false);
		if (!bWantsOpen)
		{
			PlayDoorSound(TEXT("Door_Shut"), 0.7f, 500.f);
			OnDoorEvent.Broadcast(this, EDoorEvent::Shut);
		}
	}
}

#undef LOCTEXT_NAMESPACE
