#pragma once

// What the tests in this folder share: finding things in the level, and running it one step at a time.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ChapterGame.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interaction/Interactable.h"
#include "Kismet/GameplayStatics.h"
#include "Night/NightDirector.h"
#include "Night/VisitorCharacter.h"
#include "Player/EllenCharacter.h"
#include "Tests/AutomationCommon.h"
#include "UI/ChapterHUD.h"

namespace NightTests
{
	constexpr EAutomationTestFlags LevelTest = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	inline UWorld* PlayWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::PIE || (!GIsEditor && Context.WorldType == EWorldType::Game)) && Context.World() && Context.World()->HasBegunPlay())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	template <typename ActorType>
	ActorType* Find(const TCHAR* Label = nullptr)
	{
		if (UWorld* World = PlayWorld())
		{
			for (TActorIterator<ActorType> It(World); It; ++It)
			{
				if (!Label || It->ActorHasTag(Label))
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	/** Plan position in metres, as in Tools/house_layout.py. */
	inline void PlaceEllen(double PlanX, double PlanY)
	{
		Find<AEllenCharacter>()->SetActorLocation(FVector(PlanY * 100.0, PlanX * 100.0, 90.0), false, nullptr, ETeleportType::TeleportPhysics);
	}

	/** Turns her head, and her flashlight with it. */
	inline void LookAt(const FVector& Point)
	{
		AEllenCharacter* Ellen = Find<AEllenCharacter>();
		Ellen->GetController()->SetControlRotation((Point - Ellen->GetPawnViewLocation()).Rotation());
	}

	inline AChapterHUD* Screen()
	{
		return PlayWorld()->GetFirstPlayerController()->GetHUD<AChapterHUD>();
	}

	inline void SetVariable(const TCHAR* Name, float Value)
	{
		IConsoleManager::Get().FindConsoleVariable(Name)->Set(Value, ECVF_SetByConsole);
	}

	/** Runs a level test one step at a time, giving each wait a time limit. */
	struct FScript
	{
		FAutomationTestBase& Test;

		explicit FScript(FAutomationTestBase& InTest, EChapterStart Start = EChapterStart::FreeRoam, int32 Beat = -1, float Pace = 1.f) : Test(InTest)
		{
			SetVariable(TEXT("sho.Start"), static_cast<int32>(Start));
			SetVariable(TEXT("sho.Beat"), Beat);
			SetVariable(TEXT("sho.Pace"), Pace);
			const TWeakObjectPtr<UWorld> Before = PlayWorld();
			AutomationOpenMap(TEXT("/Game/Maps/House"), /*bForceReload=*/true);
			if (!GIsEditor)
			{
				// An exported game is already in the level, so wait for the fresh one.
				Until(TEXT("the level reloads"), 20.0, [Before] { return PlayWorld() && PlayWorld() != Before.Get(); });
			}
			Until(TEXT("the level starts"), 20.0, [] { return Find<AEllenCharacter>() && Find<ANightDirector>() && Screen(); });
		}

		void Do(TFunction<void()> Step)
		{
			Test.AddCommand(new FFunctionLatentCommand([this_ = &Test, Step]
			{
				if (!this_->HasAnyErrors())
				{
					Step();
				}
				return true;
			}));
		}

		void Until(const TCHAR* What, double Limit, TFunction<bool()> Condition)
		{
			const TSharedRef<double> Started = MakeShared<double>(0.0);
			Test.AddCommand(new FFunctionLatentCommand([this_ = &Test, What = FString(What), Limit, Condition, Started]
			{
				if (*Started == 0.0)
				{
					*Started = FPlatformTime::Seconds();
				}
				if (this_->HasAnyErrors() || Condition())
				{
					return true;
				}
				if (FPlatformTime::Seconds() - *Started > Limit)
				{
					this_->AddError(FString::Printf(TEXT("Waited %.0f seconds, but never saw this: %s."), Limit, *What));
					return true;
				}
				return false;
			}));
		}

		/** Uses this thing the way the player would, as soon as it can be used. */
		template <typename ActorType>
		void Use(const TCHAR* Label, double Limit = 30.0)
		{
			Until(*FString::Printf(TEXT("%s can be used"), Label), Limit, [Name = FString(Label)]
			{
				ActorType* Thing = Find<ActorType>(*Name);
				return Thing && !IInteractable::Execute_GetInteractionPrompt(Thing, Find<AEllenCharacter>()).IsEmpty();
			});
			Do([Name = FString(Label)] { IInteractable::Execute_Interact(Find<ActorType>(*Name), Find<AEllenCharacter>()); });
		}

		/** Lights out now, with a short head start. */
		void StartHunt()
		{
			Do([]
			{
				ANightDirector* Night = Find<ANightDirector>();
				Night->HeadStartSeconds = 3.2f;
				Night->CutPower();
			});
			Until(TEXT("Tom comes out"), 15.0, [] { return Find<AVisitorCharacter>() != nullptr; });
		}
	};
}

#endif
