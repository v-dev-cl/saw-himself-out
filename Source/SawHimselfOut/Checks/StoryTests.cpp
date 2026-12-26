#include "Checks/NightScript.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraActor.h"
#include "Engine/GameViewportClient.h"
#include "Night/DeputyCharacter.h"
#include "Night/RescueScene.h"
#include "Player/PhoneComponent.h"
#include "Story/StoryDirector.h"
#include "World/BatteryPickup.h"
#include "World/DoorActor.h"
#include "World/HouseSubsystem.h"
#include "World/LampActor.h"
#include "World/StoryItem.h"

namespace StoryTests
{
	using namespace NightTests;

	AStoryDirector* Story()
	{
		return Find<AStoryDirector>();
	}

	bool IsLookingThrough(const TCHAR* Camera)
	{
		return PlayWorld()->GetFirstPlayerController()->GetViewTarget() == Find<ACameraActor>(Camera);
	}

	void Hurry(FScript& Script, float Speed)
	{
		Script.Do([Speed] { UGameplayStatics::SetGlobalTimeDilation(PlayWorld(), Speed); });
	}

	void Choose(FScript& Script, const TCHAR* What, bool bFirst, double Limit = 40.0)
	{
		Script.Until(What, Limit, [] { return Screen()->IsAsking(); });
		// The same keys the player presses.
		Script.Do([bFirst] { Screen()->HandleKey(bFirst ? EKeys::One : EKeys::Two, IE_Pressed); });
	}

	bool IsOnPhone()
	{
		const AEllenCharacter* Ellen = Find<AEllenCharacter>();
		return Ellen && !Ellen->GetPhone()->Call.IsEmpty();
	}

	void Goal(FScript& Script, const TCHAR* Words, double Limit = 40.0)
	{
		Script.Until(Words, Limit, [What = FString(Words)] { return Screen()->GetObjective().ToString().Contains(What); });
	}

	void LockUp(FScript& Script)
	{
		Goal(Script, TEXT("Lock the front door"), 60.0);
		Script.Do([] { PlaceEllen(5.6, 1.4); });
		Script.Use<ADoorActor>(TEXT("Door_Front"));
		Script.Use<AStoryItem>(TEXT("KeyHook"));
	}

	/** Opens the door for Ruiz and stays near him, until he wants an answer. */
	void MeetRuiz(FScript& Script)
	{
		Goal(Script, TEXT("Let the deputy in"), 60.0);
		Script.Do([] { PlaceEllen(5.75, 2.3); LookAt(FVector(0.0, 575.0, 130.0)); });
		Script.Use<ADoorActor>(TEXT("Door_Front"));
		Goal(Script, TEXT("Stay with"), 40.0);
		// Two steps behind him, wherever he goes.
		Script.Until(TEXT("he is done looking"), 90.0, []
		{
			if (Screen()->IsAsking())
			{
				return true;
			}
			const ADeputyCharacter* Ruiz = Story()->GetRuiz();
			const AEllenCharacter* Ellen = Find<AEllenCharacter>();
			if (FVector::Dist2D(Ruiz->GetActorLocation(), Ellen->GetActorLocation()) > 420.0)
			{
				const FVector Behind = Ruiz->GetActorLocation() - Ruiz->GetActorForwardVector() * 90.0;
				PlaceEllen(Behind.Y / 100.0, Behind.X / 100.0);
			}
			return false;
		});
	}
}

using namespace NightTests;
using namespace StoryTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTitleWorks, "SawHimselfOut.Story.TitleScreenAndOptions", LevelTest)
bool FTitleWorks::RunTest(const FString&)
{
	const TSharedRef<TWeakObjectPtr<UWorld>> Before = MakeShared<TWeakObjectPtr<UWorld>>();
	FScript Script(*this, EChapterStart::Title);
	Script.Until(TEXT("the title screen opens"), 5.0, [] { return Screen()->GetPage() == EMenuPage::Title; });
	Script.Do([this]
	{
		TestTrue(TEXT("It shows the house from outside"), IsLookingThrough(TEXT("TitleCamera")));
		// Or the mouse would point at one line and choose another.
		TestEqual(TEXT("The menu is measured in the same pixels as the mouse"), Screen()->GetScreenSize(), FVector2D(GEngine->GameViewport->Viewport->GetSizeXY()));
		const TArray<FString> Labels = Screen()->GetMenuLabels();
		for (const TCHAR* Label : {TEXT("Start"), TEXT("Skip to the night"), TEXT("Tutorial"), TEXT("Options"), TEXT("Controls"), TEXT("Credits"), TEXT("Exit")})
		{
			TestTrue(FString::Printf(TEXT("There is a line for %s"), Label), Labels.Contains(Label));
		}
		for (const TCHAR* Page : {TEXT("Controls"), TEXT("Credits"), TEXT("Options")})
		{
			TestTrue(FString::Printf(TEXT("%s opens"), Page), Screen()->PickByLabel(Page) && Screen()->GetPage() != EMenuPage::Title);
			Screen()->HandleKey(EKeys::Escape, IE_Pressed);
			TestTrue(TEXT("Esc goes back"), Screen()->GetPage() == EMenuPage::Title);
		}
		Screen()->PickByLabel(TEXT("Options"));
		const UChapterSave* Options = UChapterGame::Get(Story())->GetSave();
		const float Volume = Options->Volume;
		Screen()->HandleKey(EKeys::Left, IE_Pressed);
		TestTrue(TEXT("Left turns the volume down"), Options->Volume < Volume);
		Screen()->HandleKey(EKeys::Right, IE_Pressed);
		TestEqual(TEXT("Right turns it up again"), Options->Volume, Volume);
		Screen()->HandleKey(EKeys::Down, IE_Pressed);
		const float Music = Options->Music;
		Screen()->HandleKey(EKeys::Left, IE_Pressed);
		TestTrue(TEXT("Down moves to the music"), Options->Music < Music);
		Screen()->HandleKey(EKeys::Escape, IE_Pressed);
	});
	Script.Do([Before] { *Before = PlayWorld(); Screen()->PickByLabel(TEXT("Start")); });
	Script.Until(TEXT("the story starts"), 25.0, [Before] { return PlayWorld() && PlayWorld() != Before->Get() && Story() && Screen() && Screen()->GetPage() == EMenuPage::None && IsOnPhone(); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTutorialWorks, "SawHimselfOut.Story.TutorialCanBeFinished", LevelTest)
bool FTutorialWorks::RunTest(const FString&)
{
	const TSharedRef<TWeakObjectPtr<UWorld>> Before = MakeShared<TWeakObjectPtr<UWorld>>();
	FScript Script(*this, EChapterStart::Tutorial, -1, 6.f);
	const auto Asks = [&Script](const TCHAR* Words)
	{
		Script.Until(Words, 15.0, [What = FString(Words)] { return Screen()->GetObjective().ToString().Contains(What); });
	};
	Asks(TEXT("look around"));
	Script.Until(TEXT("looking counts"), 5.0, [] { Find<AEllenCharacter>()->GetController()->SetControlRotation(FRotator(0.f, PlayWorld()->GetTimeSeconds() * 90.f, 0.f)); return Screen()->GetObjective().ToString().Contains(TEXT("W A S D")); });
	Script.Until(TEXT("walking counts"), 5.0, [] { PlaceEllen(2.75 + 0.4 * FMath::Sin(PlayWorld()->GetTimeSeconds() * 3.0), 3.4); return Screen()->GetObjective().ToString().Contains(TEXT("lamp")); });
	Script.Use<ALampActor>(TEXT("LivingLamp"));
	Asks(TEXT("Press F"));
	Script.Do([] { Find<AEllenCharacter>()->SetFlashlight(true); });
	Asks(TEXT("batteries"));
	Script.Use<ABatteryPickup>(TEXT("BatteriesLiving"));
	Asks(TEXT("Hold Ctrl"));
	Script.Do([] { Find<AEllenCharacter>()->Crouch(); });
	Script.Until(TEXT("crouching counts"), 6.0, [] { PlaceEllen(2.75 + 0.4 * FMath::Sin(PlayWorld()->GetTimeSeconds() * 3.0), 3.4); return Screen()->GetObjective().ToString().Contains(TEXT("bathroom")); });
	Script.Do([] { PlaceEllen(8.9, 5.3); IInteractable::Execute_InteractSecondary(Find<ADoorActor>(TEXT("Door_Bathroom")), Find<AEllenCharacter>()); });
	Asks(TEXT("Hold V"));
	Script.Do([Before] { *Before = PlayWorld(); Find<AEllenCharacter>()->GetPhone()->SetSilenced(true); });
	Script.Until(TEXT("it goes back to the title screen"), 30.0, [Before] { return PlayWorld() && PlayWorld() != Before->Get() && Screen() && Screen()->GetPage() == EMenuPage::Title; });
	return true;
}

/** Every chore of the evening, from the call to the bed. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEveningPlays, "SawHimselfOut.Story.AnOrdinaryEvening", LevelTest)
bool FEveningPlays::RunTest(const FString&)
{
	const TSharedRef<float> Rug = MakeShared<float>(0.f);
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Evening), 1.f);
	Script.Until(TEXT("Danny is on the phone"), 5.0, [] { return IsOnPhone(); });
	Script.Until(TEXT("he can be heard"), 5.0, [] { return Screen()->IsSpeaking(); });
	Script.Do([this, Rug]
	{
		TestFalse(TEXT("She has no flashlight yet"), Find<AEllenCharacter>()->HasFlashlight());
		*Rug = Find<AStoryItem>(TEXT("HatchRug"))->GetActorRotation().Yaw;
		SetVariable(TEXT("sho.Pace"), 9.f);
	});
	Hurry(Script, 3.f);
	Script.Use<ADoorActor>(TEXT("Door_Closet"));
	Script.Until(TEXT("the closet shuts"), 5.0, [] { return !Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen(); });
	Script.Until(TEXT("it doesn't stay shut"), 10.0, [] { return Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen(); });
	for (const TCHAR* Box : {TEXT("PackingBox3"), TEXT("PackingBox1"), TEXT("PackingBox2")})
	{
		Script.Use<AStoryItem>(Box);
		Script.Use<AStoryItem>(Box);
		Script.Do([this] { TestTrue(TEXT("She carries it"), Find<AEllenCharacter>()->IsCarrying()); PlaceEllen(1.9, 7.8); });
		Script.Use<AStoryItem>(TEXT("BoxPlace"));
	}
	Script.Use<AStoryItem>(TEXT("Stove"));
	Script.Use<AStoryItem>(TEXT("Washer"));
	Script.Use<AStoryItem>(TEXT("KitchenTrash"));
	Script.Do([] { PlaceEllen(6.5, -0.9); });
	Script.Use<AStoryItem>(TEXT("TrashPlace"));
	Script.Use<AStoryItem>(TEXT("Pot"));
	Script.Use<AStoryItem>(TEXT("SinkPlace"));
	Script.Until(TEXT("she notices two bowls"), 10.0, []
	{
		PlaceEllen(3.6, 7.85);
		LookAt(FVector(857.0, 358.0, 84.0));
		return UChapterGame::Get(Story())->Facts.Signs.Contains(TEXT("Bowls"));
	});
	LockUp(Script);
	Script.Use<AStoryItem>(TEXT("Drawers"));
	Script.Until(TEXT("she tries the flashlight"), 10.0, [] { Find<AEllenCharacter>()->SetFlashlight(true); return Find<AEllenCharacter>()->HasFlashlight(); });
	Script.Use<AStoryItem>(TEXT("Washer"));
	Script.Do([this, Rug]
	{
		const float Turned = FMath::Abs(FRotator::NormalizeAxis(Find<AStoryItem>(TEXT("HatchRug"))->GetActorRotation().Yaw - *Rug));
		TestTrue(FString::Printf(TEXT("The rug lies the other way round now (%.0f degrees)"), Turned), Turned > 170.f);
	});
	Script.Use<AStoryItem>(TEXT("Sink"));
	Script.Use<AStoryItem>(TEXT("Mattress"));
	Script.Until(TEXT("it is night"), 20.0, [] { return Story()->GetBeat() == EStoryBeat::Window; });
	return true;
}

/** Glass breaks, she calls, the police find nobody, and then there is the glass. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightPlays, "SawHimselfOut.Story.FromTheWindowToTheHunt", LevelTest)
bool FNightPlays::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Window), 6.f);
	Script.Until(TEXT("somebody is in the house"), 15.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Burglary && Find<AVisitorCharacter>(); });
	Script.Do([this]
	{
		TestTrue(TEXT("She lies in bed"), Find<AEllenCharacter>()->IsLying());
		TestTrue(TEXT("Nobody tells her what to do"), Screen()->GetObjective().IsEmpty());
		TestTrue(TEXT("The window is broken"), Find<AStoryItem>(TEXT("BrokenPane"))->IsShown() && Find<AActor>(TEXT("Window_north_1"))->IsHidden());
		TestFalse(TEXT("The closet is shut"), Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen());
	});
	Choose(Script, TEXT("she can call"), true);
	Script.Do([] { Find<AEllenCharacter>()->GetUp(); PlaceEllen(9.0, 5.35); Find<ADoorActor>(TEXT("Door_Bathroom"))->SetLocked(true); });
	Goal(Script, TEXT("Stay hidden"), 60.0);
	Hurry(Script, 5.f);
	Script.Until(TEXT("he tries the bathroom door"), 60.0, [] { const AVisitorCharacter* He = Find<ANightDirector>()->GetVisitor(); return He && He->GetState() == EVisitorState::AtLockedDoor; });
	Script.Until(TEXT("he goes on"), 20.0, [] { const AVisitorCharacter* He = Find<ANightDirector>()->GetVisitor(); return He && He->GetState() == EVisitorState::Searching; });
	Script.Do([this]
	{
		TestTrue(TEXT("The lock held"), Find<ADoorActor>(TEXT("Door_Bathroom"))->IsLocked());
		Find<ANightDirector>()->HurryHelp(3.f);
	});
	Script.Until(TEXT("he is gone"), 20.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Visit && !Find<ANightDirector>()->GetVisitor(); });
	Hurry(Script, 3.f);
	MeetRuiz(Script);
	Script.Do([this]
	{
		TestTrue(TEXT("Ruiz turned on the light in the hall"), Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn());
		TestTrue(TEXT("Ruiz opened the closet"), Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen());
	});
	Choose(Script, TEXT("the motel or not"), true, 60.0);
	Script.Use<AStoryItem>(TEXT("Suitcases"));
	Script.Do([] { const FVector He = Story()->GetRuiz()->GetActorLocation(); PlaceEllen(He.Y / 100.0, He.X / 100.0 + 1.6); });
	LockUp(Script);
	Script.Until(TEXT("the police car is gone"), 40.0, [] { return Find<ANightDirector>()->GetRescue()->IsGone(); });
	Script.Use<AStoryItem>(TEXT("Broom"), 60.0);
	Script.Do([this] { TestTrue(TEXT("She carries the broom"), Find<AEllenCharacter>()->IsCarrying()); PlaceEllen(3.6, 7.7); });
	Script.Use<AStoryItem>(TEXT("WindowPlace"));
	Script.Until(TEXT("she leans out"), 5.0, [] { return IsLookingThrough(TEXT("GlassCamera")); });
	Script.Until(TEXT("the lights go out"), 20.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::PowerCut; });
	Script.Do([] { PlaceEllen(1.2, 1.2); });
	Script.Until(TEXT("he is in the hall"), 20.0, [] { return Find<ANightDirector>()->GetVisitor() != nullptr; });
	Script.Do([this]
	{
		const FStoryFacts& Facts = UChapterGame::Get(Story())->Facts;
		TestTrue(TEXT("The game remembers what she said"), Facts.bCalled911 && Facts.bWantedMotel);
		TestFalse(TEXT("The key is gone from the hook"), Find<AStoryItem>(TEXT("KeyOnHook"))->IsShown());
		TestTrue(TEXT("The front door won't open"), Find<ADoorActor>(TEXT("Door_Front"))->bRefuses);
		TestTrue(TEXT("The hatch is open"), Find<AStoryItem>(TEXT("HatchOpen"))->IsShown());
		TestTrue(TEXT("Nobody is coming yet"), !Screen()->GetObjective().ToString().Contains(TEXT("police")));
	});
	Script.Use<AStoryItem>(TEXT("KeyByHatch"));
	Script.Do([this] { TestFalse(TEXT("With the key it will"), Find<ADoorActor>(TEXT("Door_Front"))->bRefuses); });
	Goal(Script, TEXT("Stay hidden"), 60.0);
	return true;
}

/** The other two answers: she writes to Danny, and she stays. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTextPlays, "SawHimselfOut.Story.TextingDannyBringsHelpToo", LevelTest)
bool FTextPlays::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Window), 9.f);
	Choose(Script, TEXT("she can write"), false);
	Goal(Script, TEXT("Stay hidden"), 30.0);
	Script.Do([this]
	{
		TestFalse(TEXT("She never called"), UChapterGame::Get(Story())->Facts.bCalled911);
		TestTrue(TEXT("Danny answered"), Find<AEllenCharacter>()->GetPhone()->GetMessages().Num() >= 3);
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStayPlays, "SawHimselfOut.Story.StayingAloneInTheHouse", LevelTest)
bool FStayPlays::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Deputy), 7.f);
	Script.Until(TEXT("the car comes"), 20.0, [] { return Find<ARescueScene>() != nullptr; });
	Hurry(Script, 3.f);
	MeetRuiz(Script);
	Choose(Script, TEXT("the motel or not"), false, 60.0);
	LockUp(Script);
	Script.Until(TEXT("she wants to sweep up"), 60.0, [] { return Story()->GetBeat() == EStoryBeat::Glass; });
	Script.Do([this] { TestFalse(TEXT("The game remembers that she stayed"), UChapterGame::Get(Story())->Facts.bWantedMotel); });
	return true;
}

/** The only thing he ever says, through the bathroom door. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeSpeaks, "SawHimselfOut.Story.HeSpeaksOnceAtTheBathroomDoor", LevelTest)
bool FHeSpeaks::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Hunt), 2.f);
	Script.Do([this]
	{
		PlaceEllen(9.0, 5.35);
		ADoorActor* Door = Find<ADoorActor>(TEXT("Door_Bathroom"));
		Door->SetOpen(false);
		Door->SetLocked(true);
		TestTrue(TEXT("She locked herself in"), Door->IsLocked());
	});
	Script.Until(TEXT("he is in the hall"), 25.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Hunt; });
	// She makes a sound, now and then, until he comes.
	Script.Until(TEXT("he tries the door"), 40.0, []
	{
		const AVisitorCharacter* He = Find<ANightDirector>()->GetVisitor();
		if (He && He->GetState() == EVisitorState::Searching)
		{
			UHouseSubsystem::Get(He)->MakeNoise(Find<AEllenCharacter>()->GetActorLocation(), 2500.f, Find<AEllenCharacter>());
		}
		return He && He->GetState() == EVisitorState::AtLockedDoor;
	});
	Script.Until(TEXT("he says it"), 12.0, [] { return Screen()->GetThought().ToString().Contains(TEXT("They already looked")); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPhoneRings, "SawHimselfOut.Story.ARingingPhoneBringsHim", LevelTest)
bool FPhoneRings::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Hunt), 4.f);
	Script.Until(TEXT("Tom comes out"), 25.0, [] { return Find<ANightDirector>()->GetVisitor() != nullptr; });
	Script.Do([]
	{
		PlaceEllen(11.1, 4.1);
		Find<AEllenCharacter>()->Crouch();
		AVisitorCharacter* Tom = Find<ANightDirector>()->GetVisitor();
		Tom->Instinct = 0.f;
		Tom->SearchSpeed = 0.f;
	});
	Script.Until(TEXT("he has looked in the kitchen"), 30.0, [] { return Find<ANightDirector>()->GetVisitor()->GetState() == EVisitorState::Searching; });
	Script.Do([this]
	{
		UPhoneComponent* Phone = Find<AEllenCharacter>()->GetPhone();
		Phone->SetSilenced(true);
		Phone->Receive(FText::FromString(TEXT("Test")), FText::FromString(TEXT("Quiet")));
		TestFalse(TEXT("He doesn't hear a silenced phone"), Find<ANightDirector>()->GetVisitor()->GetState() == EVisitorState::Investigating);
		Phone->SetSilenced(false);
		Phone->Receive(FText::FromString(TEXT("Test")), FText::FromString(TEXT("Loud")));
		TestTrue(TEXT("He follows the ring"), Find<ANightDirector>()->GetVisitor()->GetState() == EVisitorState::Investigating);
	});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivedEnding, "SawHimselfOut.Story.SurvivingEndsAtTheOpenHatch", LevelTest)
bool FSurvivedEnding::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Hunt), 8.f);
	Script.Until(TEXT("the hunt starts"), 25.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Hunt; });
	Script.Do([]
	{
		PlaceEllen(8.0, -4.4);
		Find<ANightDirector>()->GetVisitor()->SearchSpeed = 0.f;
		Find<ANightDirector>()->HurryHelp(2.f);
	});
	Hurry(Script, 3.f);
	Script.Until(TEXT("the police find her"), 40.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Survived; });
	Script.Until(TEXT("it is morning, and Ruiz is there"), 15.0, [] { return Story()->GetRuiz() && Screen()->GetThought().ToString().Contains(TEXT("There's a bed down there")); });
	Script.Do([this] { TestTrue(TEXT("The hatch is open"), Find<AStoryItem>(TEXT("HatchOpen"))->IsShown()); });
	Script.Until(TEXT("the last page asks what to do next"), 40.0, [] { return Screen()->GetPage() == EMenuPage::Ending; });
	Script.Do([this] { TestTrue(TEXT("She can try again"), Screen()->GetMenuLabels().Contains(TEXT("Try the night again"))); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaughtEnding, "SawHimselfOut.Story.BeingCaughtEndsWithTheRadio", LevelTest)
bool FCaughtEnding::RunTest(const FString&)
{
	const TSharedRef<TWeakObjectPtr<UWorld>> Before = MakeShared<TWeakObjectPtr<UWorld>>();
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Hunt), 8.f);
	Script.Do([] { UChapterGame::Get(Story())->bSawCaughtEnding = false; });
	Script.Until(TEXT("the hunt starts"), 25.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Hunt; });
	Script.Do([]
	{
		const FVector Tom = Find<ANightDirector>()->GetVisitor()->GetActorLocation();
		PlaceEllen(Tom.Y / 100.0, Tom.X / 100.0 - 0.6);
	});
	Script.Until(TEXT("he catches her"), 6.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::Caught; });
	Hurry(Script, 3.f);
	Script.Until(TEXT("the house is tidy"), 25.0, [] { return IsLookingThrough(TEXT("MorningRug")); });
	Script.Do([this]
	{
		TestTrue(TEXT("The key hangs on its hook"), Find<AStoryItem>(TEXT("KeyOnHook"))->IsShown());
		TestTrue(TEXT("The rug covers the hatch"), Find<AStoryItem>(TEXT("HatchRug"))->IsShown() && !Find<AStoryItem>(TEXT("HatchOpen"))->IsShown());
		TestTrue(TEXT("Dad's car is gone"), Find<AActor>(TEXT("DadsCar"))->IsHidden());
	});
	Script.Until(TEXT("the last page asks what to do next"), 40.0, [] { return Screen()->GetPage() == EMenuPage::Ending; });
	Script.Do([Before] { *Before = PlayWorld(); Screen()->PickByLabel(TEXT("Try the night again")); });
	Script.Until(TEXT("the night starts again"), 40.0, [Before] { return PlayWorld() && PlayWorld() != Before->Get() && Story() && Find<ANightDirector>()->GetPhase() >= ENightPhase::PowerCut; });
	return true;
}

#endif
