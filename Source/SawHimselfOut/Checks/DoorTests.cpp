#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Interaction/InteractionComponent.h"
#include "Player/EllenCharacter.h"
#include "World/DoorActor.h"

namespace
{
	/** An empty game world that cleans up after itself. */
	struct FTestWorld
	{
		UWorld* World;

		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}

		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}

		template <typename ActorType>
		ActorType* Spawn(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ActorType* Actor = World->SpawnActor<ActorType>(Location, Rotation, Params);
			if (!Actor->HasActorBegunPlay())
			{
				Actor->DispatchBeginPlay();
			}
			return Actor;
		}
	};

	void Advance(ADoorActor* Door, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += 0.05f)
		{
			Door->Tick(0.05f);
		}
	}

	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoorOpensAndCloses, "SawHimselfOut.Door.OpensAndCloses", TestFlags)
bool FDoorOpensAndCloses::RunTest(const FString&)
{
	FTestWorld Test;
	ADoorActor* Door = Test.Spawn<ADoorActor>(FVector::ZeroVector);

	TestEqual(TEXT("Starts shut"), Door->GetOpenAmount(), 0.f);
	IInteractable::Execute_Interact(Door, nullptr);
	Advance(Door, 0.3f);
	TestTrue(TEXT("Swings gradually"), Door->GetOpenAmount() > 0.f && Door->GetOpenAmount() < 1.f);
	Advance(Door, 1.f);
	TestEqual(TEXT("Opens fully"), Door->GetOpenAmount(), 1.f);
	IInteractable::Execute_Interact(Door, nullptr);
	Advance(Door, 1.f);
	TestEqual(TEXT("Shuts again"), Door->GetOpenAmount(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoorRefusesPlayer, "SawHimselfOut.Door.RefusesThePlayerButNotTheStory", TestFlags)
bool FDoorRefusesPlayer::RunTest(const FString&)
{
	FTestWorld Test;
	ADoorActor* Door = Test.Spawn<ADoorActor>(FVector::ZeroVector);
	Door->SetRefusal(true, INVTEXT("Blocked."));

	IInteractable::Execute_Interact(Door, nullptr);
	Advance(Door, 1.f);
	TestEqual(TEXT("Stays shut for the player"), Door->GetOpenAmount(), 0.f);

	Door->SetOpen(true);
	Advance(Door, 1.f);
	TestEqual(TEXT("Opens for the story"), Door->GetOpenAmount(), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerReachesDoor, "SawHimselfOut.Interaction.OnlyWithinReach", TestFlags)
bool FPlayerReachesDoor::RunTest(const FString&)
{
	FTestWorld Test;
	AEllenCharacter* Ellen = Test.Spawn<AEllenCharacter>(FVector(0.f, 0.f, 84.f));
	UInteractionComponent* Interaction = Ellen->GetInteraction();

	// The leaf runs along Y, across the line of sight.
	ADoorActor* Near = Test.Spawn<ADoorActor>(FVector(120.f, -45.f, 0.f), FRotator(0.f, 90.f, 0.f));
	Interaction->UpdateFocus();
	TestTrue(TEXT("Sees a door in reach"), Interaction->GetFocusedActor() == Near);
	TestTrue(TEXT("Can use it"), Interaction->TryInteract());
	TestTrue(TEXT("It opens"), Near->IsOpen());

	Near->SetActorLocation(FVector(400.f, -45.f, 0.f));
	Interaction->UpdateFocus();
	TestNull(TEXT("Ignores a door out of reach"), Interaction->GetFocusedActor());
	TestFalse(TEXT("Can't use it"), Interaction->TryInteract());
	return true;
}

#endif
