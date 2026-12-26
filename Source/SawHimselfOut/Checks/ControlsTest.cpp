#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "InputKeyEventArgs.h"
#include "Player/EllenCharacter.h"
#include "Tests/AutomationCommon.h"
#include "World/DoorActor.h"

namespace ControlsTest
{
	static APlayerController* FindPlayer()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game) && Context.World())
			{
				return Context.World()->GetFirstPlayerController();
			}
		}
		return nullptr;
	}

	static AEllenCharacter* FindEllen()
	{
		const APlayerController* Player = FindPlayer();
		return Player ? Cast<AEllenCharacter>(Player->GetPawn()) : nullptr;
	}

	static void SendKey(const FKey& Key, EInputEvent Event)
	{
		const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		FindPlayer()->InputKey(FInputKeyEventArgs(nullptr, Device, Key, Event, FPlatformTime::Cycles64()));
	}

	static void MoveMouse(const FKey& Axis, float Delta)
	{
		const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		FindPlayer()->InputKey(FInputKeyEventArgs(nullptr, Device, Axis, Delta, 1.f / 60.f, 1, FPlatformTime::Cycles64()));
	}

	/** Plan position in metres: X runs east and Y runs north, as in Tools/house_layout.py. */
	static void PlaceEllen(double PlanX, double PlanY, float Yaw)
	{
		FindEllen()->SetActorLocation(FVector(PlanY * 100.0, PlanX * 100.0, 90.0), false, nullptr, ETeleportType::TeleportPhysics);
		FindPlayer()->SetControlRotation(FRotator(0.f, Yaw, 0.f));
	}
}

using namespace ControlsTest;

/** Presses the real keys in the real level. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FControlsWork, "SawHimselfOut.Player.ControlsWork", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FControlsWork::RunTest(const FString&)
{
	IConsoleManager::Get().FindConsoleVariable(TEXT("sho.Start"))->Set(3, ECVF_SetByConsole);
	// A fresh start, or the flashlight could still be on from another test.
	AutomationOpenMap(TEXT("/Game/Maps/House"), /*bForceReload=*/true);

	const TSharedRef<FVector> Before = MakeShared<FVector>(FVector::ZeroVector);
	const TSharedRef<FRotator> ViewBefore = MakeShared<FRotator>(FRotator::ZeroRotator);

	const auto Then = [this](TFunction<void()> Step, float SecondsAfter)
	{
		AddCommand(new FFunctionLatentCommand([this, Step]
		{
			if (!FindEllen())
			{
				AddError(TEXT("There is no player in the level."));
				return true;
			}
			Step();
			return true;
		}));
		AddCommand(new FWaitLatentCommand(SecondsAfter));
	};

	Then([] {}, 1.f);

	// Facing east, so forward is +Y in the world and right is -X.
	const auto CheckMove = [&](const TCHAR* Name, const FKey& Key, const FVector& Direction)
	{
		Then([] { PlaceEllen(2.5, 4.2, 90.f); }, 0.3f);
		Then([Before, Key] { *Before = FindEllen()->GetActorLocation(); SendKey(Key, IE_Pressed); }, 0.5f);
		Then([this, Before, Name, Key, Direction]
		{
			SendKey(Key, IE_Released);
			const FVector Moved = FindEllen()->GetActorLocation() - *Before;
			TestTrue(FString::Printf(TEXT("%s moves the right way (moved %s)"), Name, *Moved.ToCompactString()), (Moved | Direction) > 40.0);
		}, 0.3f);
	};
	CheckMove(TEXT("W"), EKeys::W, FVector(0, 1, 0));
	CheckMove(TEXT("S"), EKeys::S, FVector(0, -1, 0));
	CheckMove(TEXT("D"), EKeys::D, FVector(-1, 0, 0));
	CheckMove(TEXT("A"), EKeys::A, FVector(1, 0, 0));

	Then([ViewBefore] { *ViewBefore = FindPlayer()->GetControlRotation(); MoveMouse(EKeys::MouseX, 20.f); }, 0.2f);
	Then([this, ViewBefore]
	{
		TestTrue(TEXT("Mouse right looks right"), FRotator::NormalizeAxis(FindPlayer()->GetControlRotation().Yaw - ViewBefore->Yaw) > 1.0);
		MoveMouse(EKeys::MouseY, 20.f);
	}, 0.2f);
	Then([this, ViewBefore]
	{
		TestTrue(TEXT("Mouse up looks up"), FRotator::NormalizeAxis(FindPlayer()->GetControlRotation().Pitch - ViewBefore->Pitch) > 1.0);
	}, 0.f);

	Then([] { SendKey(EKeys::F, IE_Pressed); }, 0.3f);
	Then([this] { TestTrue(TEXT("F turns the flashlight on"), FindEllen()->IsFlashlightOn()); SendKey(EKeys::F, IE_Released); }, 0.3f);
	Then([] { SendKey(EKeys::F, IE_Pressed); }, 0.3f);
	Then([this] { TestFalse(TEXT("F turns it off again"), FindEllen()->IsFlashlightOn()); SendKey(EKeys::F, IE_Released); }, 0.3f);

	Then([] { SendKey(EKeys::LeftControl, IE_Pressed); }, 0.3f);
	Then([this] { TestTrue(TEXT("Holding Ctrl crouches"), FindEllen()->IsCrouched()); SendKey(EKeys::LeftControl, IE_Released); }, 0.3f);
	Then([this] { TestFalse(TEXT("Letting go stands up"), FindEllen()->IsCrouched()); }, 0.f);

	Then([] { SendKey(EKeys::Escape, IE_Pressed); }, 0.3f);
	Then([this] { TestTrue(TEXT("Esc pauses"), FindPlayer()->IsPaused()); SendKey(EKeys::Escape, IE_Released); }, 0.3f);
	Then([] { SendKey(EKeys::Escape, IE_Pressed); }, 0.3f);
	Then([this] { TestFalse(TEXT("Esc again continues"), FindPlayer()->IsPaused()); SendKey(EKeys::Escape, IE_Released); }, 0.3f);

	// In the bathroom, facing its door.
	const auto FindBathroomDoor = []() -> ADoorActor*
	{
		for (TActorIterator<ADoorActor> It(FindEllen()->GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("Door_Bathroom")))
			{
				return *It;
			}
		}
		return nullptr;
	};
	Then([] { PlaceEllen(7.1, 5.4, 270.f); }, 0.4f);
	Then([] { SendKey(EKeys::R, IE_Pressed); }, 0.3f);
	Then([this, FindBathroomDoor] { TestTrue(TEXT("R locks the bathroom door"), FindBathroomDoor()->IsLocked()); SendKey(EKeys::R, IE_Released); }, 0.3f);
	Then([] { SendKey(EKeys::R, IE_Pressed); }, 0.3f);
	Then([this, FindBathroomDoor] { TestFalse(TEXT("R unlocks it"), FindBathroomDoor()->IsLocked()); SendKey(EKeys::R, IE_Released); }, 0.3f);

	// In the hall, facing the same door.
	Then([] { PlaceEllen(5.75, 5.4, 90.f); }, 0.4f);
	Then([] { SendKey(EKeys::E, IE_Pressed); }, 1.2f);
	Then([this]
	{
		SendKey(EKeys::E, IE_Released);
		int32 OpenDoors = 0;
		for (TActorIterator<ADoorActor> It(FindEllen()->GetWorld()); It; ++It)
		{
			OpenDoors += It->IsOpen() ? 1 : 0;
		}
		TestEqual(TEXT("E opens the door in front, and only that one"), OpenDoors, 1);
	}, 0.f);
	return true;
}

#endif
