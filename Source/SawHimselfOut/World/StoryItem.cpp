#include "World/StoryItem.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AStoryItem::AStoryItem()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);

	AimBox = CreateDefaultSubobject<UBoxComponent>(TEXT("AimBox"));
	AimBox->SetupAttachment(Body);
	AimBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AimBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	AimBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	AimBox->SetCanEverAffectNavigation(false);
}

void AStoryItem::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (const UStaticMesh* Mesh = Body->GetStaticMesh())
	{
		const FBox Box = Mesh->GetBoundingBox();
		AimBox->SetRelativeLocation(Box.GetCenter());
		AimBox->SetBoxExtent((Box.GetExtent() + FVector(3.0)).ComponentMax(FVector(6.0)));
	}
	// Tom has to walk round the fridge, but not round a sandwich.
	Body->SetCanEverAffectNavigation(bSolid);
	Refresh();
}

void AStoryItem::BeginPlay()
{
	Super::BeginPlay();
	SetShown(!bStartsHidden);
}

void AStoryItem::Refresh()
{
	const bool bThere = !IsHidden() && !bCarried;
	Body->SetCollisionEnabled(bSolid && bThere ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	AimBox->SetCollisionEnabled(bUsable && bThere ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void AStoryItem::SetUse(const FText& NewPrompt, TFunction<void()> NewUse)
{
	Prompt = NewPrompt;
	Use = MoveTemp(NewUse);
	bUsable = true;
	Refresh();
}

void AStoryItem::ClearUse()
{
	Prompt = FText::GetEmpty();
	bUsable = false;
	Refresh();
}

void AStoryItem::SetShown(bool bShow)
{
	SetActorHiddenInGame(!bShow);
	Refresh();
}

void AStoryItem::SetCarried(USceneComponent* By)
{
	bCarried = By != nullptr;
	if (By)
	{
		AttachToComponent(By, FAttachmentTransformRules::KeepWorldTransform);
		// Held low, against her chest, so she can still see over it.
		SetActorRelativeLocation(FVector(46.f, 0.f, -56.f));
		SetActorRelativeRotation(FRotator(0.f, 0.f, 0.f));
	}
	else
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	Refresh();
}

FText AStoryItem::GetInteractionPrompt_Implementation(const APawn* User) const
{
	return bUsable ? Prompt : FText::GetEmpty();
}

void AStoryItem::Interact_Implementation(APawn* User)
{
	if (bUsable && Use)
	{
		// A copy, because using it often gives it another use.
		const TFunction<void()> Now = Use;
		Now();
	}
}
