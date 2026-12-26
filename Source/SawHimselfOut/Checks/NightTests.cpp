// Not in a folder called Tests, because Unreal leaves those out of an exported game, where these should run too.
#include "Checks/NightScript.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Night/DeputyCharacter.h"
#include "Night/RescueScene.h"
#include "Night/TalkingHeadComponent.h"
#include "Night/SuspenseComponent.h"
#include "Sound/SoundBase.h"
#include "World/BatteryPickup.h"
#include "World/DoorActor.h"
#include "World/HouseSubsystem.h"
#include "World/LampActor.h"
#include "World/PoliceCarActor.h"
#include "World/ReceiverActor.h"

using namespace NightTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLampsNeedPower, "SawHimselfOut.Night.LampsAndSwitches", LevelTest)
bool FLampsNeedPower::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([this]
	{
		ALampActor* Hall = Find<ALampActor>(TEXT("HallLight"));
		ALightSwitchActor* Switch = Find<ALightSwitchActor>(TEXT("HallSwitch"));
		AEllenCharacter* Ellen = Find<AEllenCharacter>();
		UHouseSubsystem* House = UHouseSubsystem::Get(Hall);

		PlaceEllen(5.75, 3.5);
		TestTrue(TEXT("The hall light starts on"), Hall->IsShining());
		TestTrue(TEXT("Standing under it is easy to see"), Ellen->IsLit());
		IInteractable::Execute_Interact(Switch, Ellen);
		TestFalse(TEXT("The wall switch turns it off"), Hall->IsShining());
		ALampActor* Desk = Find<ALampActor>(TEXT("EllenLamp"));
		const int32 Glows = Desk->Body->GetMaterialSlotNames().IndexOfByPredicate([](FName Slot) { return Slot.ToString().EndsWith(TEXT("_light")); });
		if (TestTrue(TEXT("The desk lamp has a bulb of its own"), Glows != INDEX_NONE))
		{
			const UMaterialInterface* Lit = Desk->Body->GetMaterial(Glows);
			Desk->SetSwitchedOn(false);
			TestTrue(TEXT("Which goes out with the lamp"), Desk->Body->GetMaterial(Glows) != Lit);
			Desk->SetSwitchedOn(true);
			TestTrue(TEXT("And comes back"), Desk->Body->GetMaterial(Glows) == Lit);
		}
		IInteractable::Execute_Interact(Switch, Ellen);
		TestTrue(TEXT("And on again"), Hall->IsShining());

		// The evening flickers the power, so set it and check at once.
		House->SetPower(false);
		TestFalse(TEXT("No power, no light"), Hall->IsShining());
		TestFalse(TEXT("The dark hides her"), Ellen->IsLit());
		Ellen->SetFlashlight(true);
		TestTrue(TEXT("Her flashlight gives her away"), Ellen->IsLit());
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTomGetsEverywhere, "SawHimselfOut.Night.OpenDoorsNeverTrapTom", LevelTest)
bool FTomGetsEverywhere::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([]
	{
		for (TActorIterator<ADoorActor> It(PlayWorld()); It; ++It)
		{
			It->SetOpen(true);
		}
	});
	Script.Until(TEXT("every door stops moving"), 5.0, []
	{
		for (TActorIterator<ADoorActor> It(PlayWorld()); It; ++It)
		{
			if (It->IsActorTickEnabled())
			{
				return false;
			}
		}
		return true;
	});
	// Paths are worked out again in the background after anything moves.
	AddCommand(new FWaitLatentCommand(1.5f));
	Script.Do([this]
	{
		UWorld* World = PlayWorld();
		const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		const FVector Reach(30.f, 30.f, 150.f);
		FNavLocation Start, End;
		TestTrue(TEXT("Tom starts somewhere he can walk"), Navigation->ProjectPointToNavigation(Find<ATargetPoint>(TEXT("Hatch"))->GetActorLocation(), Start, Reach));
		for (TActorIterator<ATargetPoint> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("Room")) || It->ActorHasTag(TEXT("Yard")))
			{
				const UNavigationPath* Path = Navigation->ProjectPointToNavigation(It->GetActorLocation(), End, Reach)
					? UNavigationSystemV1::FindPathToLocationSynchronously(World, Start.Location, End.Location) : nullptr;
				TestTrue(FString::Printf(TEXT("He can reach %s at %s"), *It->GetName(), *It->GetActorLocation().ToCompactString()),
					Path && Path->IsValid() && !Path->IsPartial());
			}
		}
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTomWalks, "SawHimselfOut.Night.TomReallyWalks", LevelTest)
bool FTomWalks::RunTest(const FString&)
{
	struct FSeen { double Moved = 0.0; FVector Last = FVector::ZeroVector; double Near[2] = {1e9, 1e9}; double Far[2] = {-1e9, -1e9}; };
	const TSharedRef<FSeen> Seen = MakeShared<FSeen>();
	FScript Script(*this);
	Script.Do([] { PlaceEllen(11.1, 4.1); Find<AEllenCharacter>()->Crouch(); });
	Script.StartHunt();
	Script.Do([Seen] { Seen->Last = Find<AVisitorCharacter>()->GetActorLocation(); });
	Script.Until(TEXT("Tom covers six metres"), 25.0, [Seen]
	{
		const AVisitorCharacter* Tom = Find<AVisitorCharacter>();
		const FVector Here = Tom->GetActorLocation();
		Seen->Moved += FVector::Dist2D(Here, Seen->Last);
		Seen->Last = Here;
		const TCHAR* Feet[] = {TEXT("foot_l"), TEXT("foot_r")};
		for (int32 i = 0; i < 2; ++i)
		{
			const double Ahead = (Tom->GetMesh()->GetSocketLocation(Feet[i]) - Here) | Tom->GetActorForwardVector();
			Seen->Near[i] = FMath::Min(Seen->Near[i], Ahead);
			Seen->Far[i] = FMath::Max(Seen->Far[i], Ahead);
		}
		return Seen->Moved > 600.0;
	});
	Script.Do([this, Seen]
	{
		for (int32 i = 0; i < 2; ++i)
		{
			TestTrue(FString::Printf(TEXT("Foot %d swings with each step (%.0f cm)"), i + 1, Seen->Far[i] - Seen->Near[i]), Seen->Far[i] - Seen->Near[i] > 30.0);
		}
		const int32 Steps = Find<AVisitorCharacter>()->GetStepCount();
		TestTrue(FString::Printf(TEXT("Each step is heard (%d in 6 m)"), Steps), Steps >= 6 && Steps <= 16);
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTomFindsHer, "SawHimselfOut.Night.TomCatchesSomeoneWhoStandsInTheLight", LevelTest)
bool FTomFindsHer::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([] { PlaceEllen(5.75, 2.0); Find<AEllenCharacter>()->SetFlashlight(true); });
	Script.StartHunt();
	Script.Until(TEXT("Tom chases her"), 25.0, [] { return Find<AVisitorCharacter>()->GetState() == EVisitorState::Chasing || Find<ANightDirector>()->GetPhase() == ENightPhase::Caught; });
	Script.Until(TEXT("Tom catches her"), 15.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Caught; });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLockHolds, "SawHimselfOut.Night.BathroomLockHoldsOnce", LevelTest)
bool FLockHolds::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([this]
	{
		PlaceEllen(8.9, 5.3);
		ADoorActor* Door = Find<ADoorActor>(TEXT("Door_Bathroom"));
		AEllenCharacter* Ellen = Find<AEllenCharacter>();
		TestFalse(TEXT("It can be locked from inside"), IInteractable::Execute_GetSecondaryPrompt(Door, Ellen).IsEmpty());
		IInteractable::Execute_InteractSecondary(Door, Ellen);
		TestTrue(TEXT("It is locked"), Door->IsLocked());
	});
	Script.StartHunt();
	// A noise in the bathroom brings him to the door, twice.
	const auto CallHim = [] { UHouseSubsystem::Get(Find<AEllenCharacter>())->MakeNoise(Find<AEllenCharacter>()->GetActorLocation(), 3000.f, Find<AEllenCharacter>()); };
	Script.Do(CallHim);
	Script.Until(TEXT("Tom tries the locked door"), 25.0, [] { return Find<AVisitorCharacter>()->GetState() == EVisitorState::AtLockedDoor; });
	Script.Until(TEXT("Tom gives up"), 12.0, [] { return Find<AVisitorCharacter>()->GetState() == EVisitorState::Searching; });
	Script.Do([this]
	{
		TestTrue(TEXT("The lock held"), Find<ADoorActor>(TEXT("Door_Bathroom"))->IsLocked());
		TestTrue(TEXT("She is still safe"), Find<ANightDirector>()->GetPhase() == ENightPhase::Hunt);
	});
	Script.Do(CallHim);
	Script.Until(TEXT("The lock breaks the second time"), 30.0, [] { return Find<ADoorActor>(TEXT("Door_Bathroom"))->IsOpen(); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHidingWorks, "SawHimselfOut.Night.HidingInTheClosetSurvives", LevelTest)
bool FHidingWorks::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([] { PlaceEllen(11.1, 4.1); Find<AEllenCharacter>()->Crouch(); Find<ANightDirector>()->HuntSeconds = 20.f; });
	Script.StartHunt();
	// Surviving only means something if he was really looking.
	Script.Until(TEXT("Tom searches beyond the closet he came from"), 14.0, []
	{
		const AVisitorCharacter* Tom = Find<AVisitorCharacter>();
		return Tom && FVector::Dist2D(Tom->GetActorLocation(), FVector(798.0, 595.0, 0.0)) > 300.0;
	});
	Script.Until(TEXT("The police come"), 30.0, [] { return Find<ANightDirector>()->GetPhase() >= ENightPhase::Rescue; });
	Script.Do([this] { TestTrue(TEXT("She is still hidden"), Find<ANightDirector>()->GetPhase() == ENightPhase::Rescue); });
	// All the way through the house to the closet at the back.
	Script.Until(TEXT("A deputy finds her"), 45.0, [] { return Find<ARescueScene>()->HasFoundHer(); });
	Script.Do([this]
	{
		TestFalse(TEXT("Tom is gone"), IsValid(Find<AVisitorCharacter>()));
		TestTrue(TEXT("He came to her"), FVector::Dist2D(Find<ARescueScene>()->GetDeputy(true)->GetActorLocation(), Find<AEllenCharacter>()->GetActorLocation()) < 300.0);
	});
	Script.Until(TEXT("She survived"), 20.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Survived; });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBatteryRunsDown, "SawHimselfOut.Night.FlashlightRunsDown", LevelTest)
bool FBatteryRunsDown::RunTest(const FString&)
{
	FScript Script(*this);
	AddCommand(new FWaitLatentCommand(0.5f));
	Script.Do([this]
	{
		AEllenCharacter* Ellen = Find<AEllenCharacter>();
		TestEqual(TEXT("It costs nothing while it is off"), Ellen->GetBattery(), 1.f);
		Ellen->BatterySeconds = 2.f;
		Ellen->SetFlashlight(true);
	});
	Script.Until(TEXT("the flashlight dies"), 6.0, [] { return Find<AEllenCharacter>()->GetBattery() <= 0.f; });
	Script.Do([this]
	{
		AEllenCharacter* Ellen = Find<AEllenCharacter>();
		TestFalse(TEXT("It goes out"), Ellen->IsFlashlightOn());
		Ellen->SetFlashlight(true);
		TestFalse(TEXT("It stays out without batteries"), Ellen->IsFlashlightOn());

		ABatteryPickup* Spare = Find<ABatteryPickup>();
		const float Charge = Spare->Charge;
		IInteractable::Execute_Interact(Spare, Ellen);
		TestEqual(TEXT("New batteries fill it up"), Ellen->GetBattery(), Charge);
		TestFalse(TEXT("They are used up"), IsValid(Spare));
		Ellen->SetFlashlight(true);
		TestTrue(TEXT("It works again"), Ellen->IsFlashlightOn());
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPowerCutIsExplained, "SawHimselfOut.Night.DeadSwitchesSayWhy", LevelTest)
bool FPowerCutIsExplained::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([this]
	{
		AEllenCharacter* Ellen = Find<AEllenCharacter>();
		ALampActor* Hall = Find<ALampActor>(TEXT("HallLight"));
		AReceiverActor* Television = Find<AReceiverActor>(TEXT("Television"));
		AReceiverActor* Radio = Find<AReceiverActor>(TEXT("Radio"));
		UHouseSubsystem* House = UHouseSubsystem::Get(Ellen);
		const AChapterHUD* Screen = Ellen->GetController<APlayerController>()->GetHUD<AChapterHUD>();

		House->SetPower(true);
		IInteractable::Execute_Interact(Television, Ellen);
		IInteractable::Execute_Interact(Radio, Ellen);
		TestTrue(TEXT("The television finds static"), Television->IsPlaying() && Television->Screen->IsVisible() && Television->Glow->IsVisible());
		TestTrue(TEXT("So does the radio"), Radio->IsPlaying());

		House->SetPower(false);
		TestFalse(TEXT("The television dies with the power"), Television->IsPlaying() || Television->Screen->IsVisible() || Television->Glow->IsVisible());
		TestTrue(TEXT("The radio has batteries"), Radio->IsPlaying());

		for (AActor* Dead : TArray<AActor*>{Find<ALightSwitchActor>(TEXT("HallSwitch")), Television})
		{
			AChapterHUD::ShowThought(Ellen, FText::GetEmpty());
			IInteractable::Execute_Interact(Dead, Ellen);
			TestFalse(FString::Printf(TEXT("She says why %s does nothing"), *Dead->GetName()), Screen->GetThought().IsEmpty());
		}
		House->SetPower(true);
		TestTrue(TEXT("Pressing a dead switch changes nothing"), Hall->IsShining() && Television->IsPlaying());
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRadioLuresTom, "SawHimselfOut.Night.RadioLuresTomAndHeTurnsItOff", LevelTest)
bool FRadioLuresTom::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([] { PlaceEllen(11.1, 4.1); Find<AEllenCharacter>()->Crouch(); });
	Script.StartHunt();
	Script.Do([] { Find<AReceiverActor>(TEXT("Radio"))->SetOn(true); });
	Script.Until(TEXT("Tom goes to look"), 6.0, [] { return Find<AVisitorCharacter>()->GetState() == EVisitorState::Investigating; });
	Script.Until(TEXT("Tom turns the radio off"), 30.0, [] { return !Find<AReceiverActor>(TEXT("Radio"))->IsPlaying(); });
	Script.Do([this]
	{
		const double Away = FVector::Dist2D(Find<AVisitorCharacter>()->GetActorLocation(), Find<AReceiverActor>(TEXT("Radio"))->GetActorLocation());
		TestTrue(FString::Printf(TEXT("He was standing next to it (%.0f cm)"), Away), Away < 230.0);
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoWayOut, "SawHimselfOut.Night.TomFollowsHerOutsideAndTheYardEnds", LevelTest)
bool FNoWayOut::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([] { PlaceEllen(60.0, -5.0); });
	Script.Until(TEXT("the trees turn her back"), 2.0, []
	{
		return Find<ANightDirector>()->Yard.ExpandBy(1.0).IsInside(FVector2D(Find<AEllenCharacter>()->GetActorLocation()));
	});
	Script.Do([this]
	{
		const AEllenCharacter* Ellen = Find<AEllenCharacter>();
		TestFalse(TEXT("She says so"), Ellen->GetController<APlayerController>()->GetHUD<AChapterHUD>()->GetThought().IsEmpty());
		PlaceEllen(0.5, -6.0);
	});
	Script.StartHunt();
	Script.Until(TEXT("Tom comes out of the house"), 40.0, []
	{
		// Any side will do. He searches the whole yard.
		const FBox2D House(FVector2D(0.0, 0.0), FVector2D(900.0, 1200.0));
		return !House.ExpandBy(50.0).IsInside(FVector2D(Find<AVisitorCharacter>()->GetActorLocation()));
	});
	return true;
}

/** Stands Tom in the hall with his back to her, too slow to go anywhere. */
static void HoldTomInTheHall()
{
	AVisitorCharacter* Tom = Find<AVisitorCharacter>();
	Tom->SearchSpeed = 0.f;
	Tom->GetCharacterMovement()->MaxWalkSpeed = 0.f;
	Tom->GetCharacterMovement()->bOrientRotationToMovement = false;
	Tom->SetActorLocationAndRotation(FVector(150.0, 575.0, 92.0), FRotator(0.f, 180.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFeelsLight, "SawHimselfOut.Night.TomFeelsAFlashlightOnHisBack", LevelTest)
bool FFeelsLight::RunTest(const FString&)
{
	const TSharedRef<double> Since = MakeShared<double>(0.0);
	FScript Script(*this);
	Script.Do([] { PlaceEllen(11.1, 4.1); Find<AEllenCharacter>()->Crouch(); });
	Script.StartHunt();
	Script.Do([Since]
	{
		HoldTomInTheHall();
		PlaceEllen(5.75, 5.7);
		LookAt(Find<AVisitorCharacter>()->GetActorLocation());
		*Since = FPlatformTime::Seconds();
	});
	Script.Until(TEXT("a moment passes in the dark"), 5.0, [this, Since]
	{
		const EVisitorState State = Find<AVisitorCharacter>()->GetState();
		TestFalse(TEXT("He notices nothing while the light is off"), State == EVisitorState::Turning || State == EVisitorState::Chasing);
		return FPlatformTime::Seconds() - *Since > 1.5;
	});
	Script.Do([this]
	{
		LookAt(Find<AVisitorCharacter>()->GetActorLocation());
		Find<AEllenCharacter>()->SetFlashlight(true);
		TestFalse(TEXT("His back is still turned"), Find<AVisitorCharacter>()->CanSee(Find<AEllenCharacter>()));
	});
	Script.Until(TEXT("He feels the light and turns round"), 2.0, []
	{
		LookAt(Find<AVisitorCharacter>()->GetActorLocation());
		return Find<AVisitorCharacter>()->GetState() == EVisitorState::Turning;
	});
	Script.Until(TEXT("He sees who is holding it"), 3.0, [] { return Find<AVisitorCharacter>()->GetState() == EVisitorState::Chasing; });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLightOutInTime, "SawHimselfOut.Night.PuttingTheLightOutInTimeOnlyMakesHimLook", LevelTest)
bool FLightOutInTime::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([] { PlaceEllen(11.1, 4.1); Find<AEllenCharacter>()->Crouch(); });
	Script.StartHunt();
	Script.Do([]
	{
		HoldTomInTheHall();
		PlaceEllen(5.75, 5.7);
		LookAt(Find<AVisitorCharacter>()->GetActorLocation());
		Find<AEllenCharacter>()->SetFlashlight(true);
	});
	Script.Until(TEXT("He feels the light"), 2.5, []
	{
		LookAt(Find<AVisitorCharacter>()->GetActorLocation());
		return Find<AVisitorCharacter>()->GetState() == EVisitorState::Turning;
	});
	Script.Do([] { Find<AEllenCharacter>()->SetFlashlight(false); });
	Script.Until(TEXT("He goes to look where the light was"), 4.0, [this]
	{
		TestFalse(TEXT("He doesn't see her in the dark"), Find<AVisitorCharacter>()->GetState() == EVisitorState::Chasing);
		return Find<AVisitorCharacter>()->GetState() == EVisitorState::Investigating;
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicRises, "SawHimselfOut.Night.MusicRisesAsTomGetsCloser", LevelTest)
bool FMusicRises::RunTest(const FString&)
{
	const TSharedRef<TArray<float>> Heard = MakeShared<TArray<float>>();
	const auto Suspense = [] { return Find<ANightDirector>()->GetSuspense(); };
	FScript Script(*this);
	Script.Do([] { PlaceEllen(11.1, 4.1); Find<AEllenCharacter>()->Crouch(); });
	Script.StartHunt();
	// Far across the yard, then outside the bedroom, then in the same room with his back turned.
	for (const FVector& Where : {FVector(-1400.0, 575.0, 60.0), FVector(250.0, 575.0, 92.0), FVector(180.0, 1020.0, 92.0)})
	{
		Script.Do([Where]
		{
			HoldTomInTheHall();
			Find<AVisitorCharacter>()->SetActorLocationAndRotation(Where, FRotator(0.f, 180.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		});
		AddCommand(new FWaitLatentCommand(4.f));
		Script.Do([Heard, Suspense] { Heard->Append({Suspense()->GetTension(), Suspense()->GetLayer(1) + Suspense()->GetLayer(2)}); });
	}
	Script.Do([this, Heard]
	{
		const TArray<float>& H = *Heard;
		TestTrue(FString::Printf(TEXT("Tension rises with each step closer (%.2f, %.2f, %.2f)"), H[0], H[2], H[4]), H[0] + 0.1f < H[2] && H[2] + 0.1f < H[4]);
		TestTrue(FString::Printf(TEXT("So does the music (%.2f, %.2f, %.2f)"), H[1], H[3], H[5]), H[1] < 0.1f && H[3] > H[1] && H[5] > H[3] + 0.3f);
		Find<AVisitorCharacter>()->ChaseSpeed = 0.f;  // Or he would have her before the music gets there.
		// Out of the closet, in front of him.
		PlaceEllen(8.6, 3.2);
		Find<AVisitorCharacter>()->SetActorRotation(FRotator(0.f, (Find<AEllenCharacter>()->GetActorLocation() - Find<AVisitorCharacter>()->GetActorLocation()).Rotation().Yaw, 0.f));
		Find<AEllenCharacter>()->SetFlashlight(true);
	});
	Script.Until(TEXT("The chase has its own music"), 6.0, [Suspense] { return Suspense()->GetLayer(3) > 0.5f; });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStepsFitTheFloor, "SawHimselfOut.Night.StepsSoundLikeTheFloor", LevelTest)
bool FStepsFitTheFloor::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([this]
	{
		const UHouseSubsystem* House = UHouseSubsystem::Get(Find<AEllenCharacter>());
		const auto At = [House](double X, double Y, double Z = 2.0) { return House->GetGroundAt(FVector(Y * 100.0, X * 100.0, Z), Find<AEllenCharacter>()); };
		TestTrue(TEXT("The living room is wood"), At(2.75, 3.4) == EGroundKind::Wood);
		TestTrue(TEXT("So is the porch"), At(5.0, -1.0) == EGroundKind::Wood);
		TestTrue(TEXT("The bathroom is tiled"), At(8.9, 5.3) == EGroundKind::Tile);
		TestTrue(TEXT("The drive is gravel"), At(5.75, -9.0, -40.0) == EGroundKind::Gravel);
		TestTrue(TEXT("The garden is leaves"), At(0.5, -6.0, -40.0) == EGroundKind::Leaves);
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPoliceSeen, "SawHimselfOut.Night.ThePoliceAreSeenFromTheYard", LevelTest)
bool FPoliceSeen::RunTest(const FString&)
{
	const TSharedRef<double> FoundAt = MakeShared<double>(0.0);
	FScript Script(*this);
	// Behind Dad's car, where the night used to end with nobody there.
	Script.Do([] { PlaceEllen(8.0, -4.4); Find<AEllenCharacter>()->Crouch(); Find<ANightDirector>()->HuntSeconds = 5.f; });
	Script.StartHunt();
	Script.Do([] { Find<AVisitorCharacter>()->SearchSpeed = 0.f; });
	Script.Until(TEXT("A car comes up the drive"), 12.0, [] { return Find<APoliceCarActor>() != nullptr; });
	Script.Until(TEXT("It stops by the house"), 15.0, [] { return Find<APoliceCarActor>()->HasStopped(); });
	Script.Do([this]
	{
		const double Away = FVector::Dist2D(Find<APoliceCarActor>()->GetActorLocation(), Find<AEllenCharacter>()->GetActorLocation());
		TestTrue(FString::Printf(TEXT("She can't miss it (%.0f cm away)"), Away), Away < 900.0);
		TestTrue(TEXT("The night isn't over yet"), Find<ANightDirector>()->GetPhase() == ENightPhase::Rescue);
	});
	Script.Until(TEXT("Two deputies get out"), 6.0, [] { return Find<ARescueScene>()->GetDeputy(true) && Find<ARescueScene>()->GetDeputy(false); });
	Script.Until(TEXT("One of them comes to her"), 25.0, [] { return Find<ARescueScene>()->HasFoundHer(); });
	Script.Do([FoundAt] { *FoundAt = PlayWorld()->GetTimeSeconds(); });
	Script.Until(TEXT("The night ends"), 20.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Survived; });
	Script.Do([this, FoundAt] { TestTrue(TEXT("She has time to look at them first"), PlayWorld()->GetTimeSeconds() - *FoundAt > 6.0); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarStops, "SawHimselfOut.Night.ThePoliceCarStopsForHer", LevelTest)
bool FCarStops::RunTest(const FString&)
{
	FScript Script(*this);
	Script.Do([] { PlaceEllen(5.75, -19.0); Find<ANightDirector>()->HuntSeconds = 3.f; });
	Script.StartHunt();
	Script.Until(TEXT("The car stops"), 25.0, [] { return Find<APoliceCarActor>() && Find<APoliceCarActor>()->HasStopped(); });
	Script.Do([this]
	{
		const double Gap = Find<AEllenCharacter>()->GetActorLocation().X - Find<APoliceCarActor>()->GetActorLocation().X - 280.0;
		TestTrue(FString::Printf(TEXT("It stopped before it reached her (%.0f cm short)"), Gap), Gap > 30.0);
	});
	return true;
}

/** These are loaded by name, so an exported game leaves them out without a word unless it is told to keep them. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSoundsExist, "SawHimselfOut.Export.EverySoundIsThere", LevelTest)
bool FSoundsExist::RunTest(const FString&)
{
	for (const TCHAR* Name : {
		TEXT("Battery"), TEXT("Box_Drop"), TEXT("Box_Lift"), TEXT("Car_Door"), TEXT("Car_Engine"), TEXT("Car_Gravel"), TEXT("Car_Stop"), TEXT("Door_Break"),
		TEXT("Door_Open"), TEXT("Door_Rattle"), TEXT("Door_Shut"), TEXT("Floor_Creak_1"), TEXT("Floor_Creak_2"), TEXT("Floor_Creak_3"), TEXT("Hatch"),
		TEXT("Keys"), TEXT("Knock_Below"), TEXT("Knock_Slow"), TEXT("Lock"), TEXT("Menu_Move"), TEXT("Menu_Pick"), TEXT("Music_Hunt_1"), TEXT("Music_Hunt_2"),
		TEXT("Music_Hunt_3"), TEXT("Music_Hunt_4"), TEXT("Music_Rescue"), TEXT("Music_Title"), TEXT("Paper"), TEXT("Phone_Buzz"), TEXT("Phone_Dial"), TEXT("Phone_Ring"),
		TEXT("Phone_Send"), TEXT("Police_Radio"), TEXT("Power_Down"), TEXT("Radio_Static"), TEXT("Rain_Outside"), TEXT("Rain_Roof"), TEXT("Siren"), TEXT("Siren_Near"),
		TEXT("Step_Ellen_1"), TEXT("Step_Ellen_2"), TEXT("Step_Ellen_3"), TEXT("Step_Ellen_4"), TEXT("Step_Ellen_5"), TEXT("Step_Ellen_6"), TEXT("Step_Gravel_1"),
		TEXT("Step_Gravel_2"), TEXT("Step_Gravel_3"), TEXT("Step_Gravel_4"), TEXT("Step_Gravel_5"), TEXT("Step_Leaves_1"), TEXT("Step_Leaves_2"), TEXT("Step_Leaves_3"),
		TEXT("Step_Leaves_4"), TEXT("Step_Leaves_5"), TEXT("Step_Tile_1"), TEXT("Step_Tile_2"), TEXT("Step_Tile_3"), TEXT("Step_Tile_4"), TEXT("Step_Tile_5"),
		TEXT("Step_Tom_1"), TEXT("Step_Tom_2"), TEXT("Step_Tom_3"), TEXT("Step_Tom_4"), TEXT("Step_Tom_5"), TEXT("Step_Tom_6"), TEXT("Switch"), TEXT("TV_Static"),
		TEXT("Tape_Tear"), TEXT("Tom_Breath"), TEXT("Tom_Notice"), TEXT("Wind"), TEXT("Bag"), TEXT("Bowl"), TEXT("Bowl_Sink"), TEXT("Broom"),
		TEXT("Brush_Teeth"), TEXT("Drawer_1"), TEXT("Drawer_2"), TEXT("Drawer_3"), TEXT("Glass_Break"), TEXT("Hollow"), TEXT("Lie_Down"), TEXT("Soup"), TEXT("Stove_On"),
		TEXT("Tape_Rip"), TEXT("Washer"), TEXT("Washer_Done")})
	{
		TestNotNull(Name, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)));
	}
	for (const TCHAR* Name : {TEXT("/Game/Materials/M_Tape.M_Tape"), TEXT("/Game/Characters/Talk_Deputy/Talk_Deputy/SkeletalMeshes/Talk_Deputy.Talk_Deputy")})
	{
		TestNotNull(Name, LoadObject<UObject>(nullptr, Name));
	}
	// Every line of the script, and the mouths to go with it.
	TArray<FAssetData> Voices;
	IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game/Audio/Voices"), Voices);
	TestTrue(FString::Printf(TEXT("All the voices are there (%d)"), Voices.Num()), Voices.Num() >= 101);
	for (const FAssetData& Voice : Voices)
	{
		const USoundBase* Line = Cast<USoundBase>(Voice.GetAsset());
		TestTrue(FString::Printf(TEXT("%s can be heard"), *Voice.AssetName.ToString()), Line && Line->GetDuration() > 0.4f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouthsMove, "SawHimselfOut.Export.TheDeputiesMoveTheirMouths", LevelTest)
bool FMouthsMove::RunTest(const FString&)
{
	FScript Script(*this);
	const TSharedRef<double> Most = MakeShared<double>(0.0);
	for (const bool bRuiz : {true, false})
	{
		const FString Line = bRuiz ? TEXT("3_20") : TEXT("6_10");
		Script.Do([this, bRuiz, Line, Most]
		{
			*Most = 0.0;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ADeputyCharacter* Deputy = PlayWorld()->SpawnActor<ADeputyCharacter>(FVector(260.0, 275.0, 92.0), FRotator::ZeroRotator, Params);
			Deputy->SetIsRuiz(bRuiz);
			USoundBase* Voice = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/Voices/V_%s.V_%s"), *Line, *Line));
			if (TestNotNull(TEXT("The line"), Voice))
			{
				Deputy->Say(Line, Voice);
			}
		});
		Script.Until(bRuiz ? TEXT("Ruiz moves his mouth") : TEXT("the other deputy moves his mouth"), 5.0, [Most]
		{
			for (const TPair<FName, float>& Shape : Find<ADeputyCharacter>()->GetTalkingHead()->GetMorphTargetCurves())
			{
				*Most = FMath::Max(*Most, FMath::Abs(static_cast<double>(Shape.Value)));
			}
			return Find<ADeputyCharacter>()->GetTalkingHead()->IsSaying() && *Most > 0.25;
		});
		Script.Do([] { Find<ADeputyCharacter>()->Destroy(); });
	}
	return true;
}

#endif
