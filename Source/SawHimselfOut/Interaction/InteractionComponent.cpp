#include "Interaction/InteractionComponent.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Interaction/Interactable.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateFocus();
}

void UInteractionComponent::UpdateFocus()
{
	FocusedActor.Reset();

	const APawn* Pawn = Cast<APawn>(GetOwner());
	const UWorld* World = GetWorld();
	if (!Pawn || !World)
	{
		return;
	}

	// The camera when there is a player, the pawn's eyes otherwise.
	FVector Start;
	FRotator View;
	if (const AController* Controller = Pawn->GetController())
	{
		Controller->GetPlayerViewPoint(Start, View);
	}
	else
	{
		Pawn->GetActorEyesViewPoint(Start, View);
	}

	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(Interaction), /*bTraceComplex=*/false, Pawn);
	if (World->LineTraceSingleByChannel(Hit, Start, Start + View.Vector() * Reach, ECC_Visibility, Params))
	{
		AActor* HitActor = Hit.GetActor();
		if (HitActor && HitActor->Implements<UInteractable>())
		{
			FocusedActor = HitActor;
		}
	}
}

FText UInteractionComponent::GetPrompt() const
{
	const AActor* Actor = FocusedActor.Get();
	return Actor ? IInteractable::Execute_GetInteractionPrompt(Actor, Cast<APawn>(GetOwner())) : FText::GetEmpty();
}

bool UInteractionComponent::TryInteract()
{
	AActor* Actor = FocusedActor.Get();
	if (!Actor || GetPrompt().IsEmpty())
	{
		return false;
	}
	IInteractable::Execute_Interact(Actor, Cast<APawn>(GetOwner()));
	return true;
}

FText UInteractionComponent::GetSecondaryPrompt() const
{
	const AActor* Actor = FocusedActor.Get();
	return Actor ? IInteractable::Execute_GetSecondaryPrompt(Actor, Cast<APawn>(GetOwner())) : FText::GetEmpty();
}

bool UInteractionComponent::TryInteractSecondary()
{
	AActor* Actor = FocusedActor.Get();
	if (!Actor || GetSecondaryPrompt().IsEmpty())
	{
		return false;
	}
	IInteractable::Execute_InteractSecondary(Actor, Cast<APawn>(GetOwner()));
	return true;
}
