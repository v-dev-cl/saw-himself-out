#include "Checks/NightScript.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraActor.h"
#include "Engine/GameViewportClient.h"
#include "Player/PhoneComponent.h"
#include "Story/StoryDirector.h"
#include "World/BatteryPickup.h"
#include "World/DoorActor.h"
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

	void LockUp(FScript& Script)
	{
		Script.Until(TEXT("It is time to lock up"), 60.0, [] { return Story()->GetBeat() == EStoryBeat::LockUp; });
		Script.Do([] { PlaceEllen(5.6, 1.4); });
		Script.Use<ADoorActor>(TEXT("Door_Front"));
		Script.Use<AStoryItem>(TEXT("KeyHook"));
		Script.Use<AStoryItem>(TEXT("Mattress"));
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
		for (const TCHAR* Label : {TEXT("Start"), TEXT("Skip to the hunt"), TEXT("Tutorial"), TEXT("Options"), TEXT("Controls"), TEXT("Credits"), TEXT("Exit")})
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
	Script.Until(TEXT("the story starts"), 25.0, [Before] { return PlayWorld() && PlayWorld() != Before->Get() && Story() && Screen() && IsLookingThrough(TEXT("TapeCamera")); });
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

/** Everything from the first tape to the lights going out, letting him in. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryPlays, "SawHimselfOut.Story.FromTheTapeToTheHunt", LevelTest)
bool FStoryPlays::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Tape), 1.f);
	Script.Until(TEXT("it starts with the tape"), 5.0, [] { return IsLookingThrough(TEXT("TapeCamera")); });
	Script.Do([] { SetVariable(TEXT("sho.Pace"), 9.f); });
	Hurry(Script, 3.f);
	Script.Use<ADoorActor>(TEXT("Door_Closet"));
	Script.Until(TEXT("the closet shuts"), 5.0, [] { return !Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen(); });
	Script.Until(TEXT("it doesn't stay shut"), 10.0, [] { return Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen(); });
	for (const TCHAR* Box : {TEXT("PackingBox1"), TEXT("PackingBox2"), TEXT("PackingBox3")})
	{
		Script.Use<AStoryItem>(Box);
		Script.Do([this] { TestTrue(TEXT("She carries it"), Find<AEllenCharacter>()->IsCarrying()); PlaceEllen(1.9, 7.8); });
		Script.Use<AStoryItem>(TEXT("BoxPlace"));
	}
	Script.Use<AStoryItem>(TEXT("Thermostat"));
	Script.Use<AStoryItem>(TEXT("Sandwich"));
	Choose(Script, TEXT("Tom asks to come"), true);
	// Nothing happens on the porch while she is standing on it.
	Script.Do([] { PlaceEllen(4.8, -1.2); });
	Script.Until(TEXT("she is sent back inside"), 20.0, [] { return Screen()->GetObjective().ToString().Contains(TEXT("inside")); });
	Script.Do([this] { TestNull(TEXT("Tom waits until she is in"), Story()->GetGuest()); PlaceEllen(5.75, 1.6); LookAt(FVector(0.0, 575.0, 130.0)); });
	Script.Until(TEXT("Tom knocks"), 20.0, [] { return Screen()->GetObjective().ToString().Contains(TEXT("Answer")); });
	Script.Use<ADoorActor>(TEXT("Door_Front"), 40.0);
	Choose(Script, TEXT("the chain or not"), true);
	Script.Until(TEXT("Tom comes in"), 30.0, [] { return Story()->GetBeat() == EStoryBeat::Tour; });
	Script.Do([this]
	{
		TestTrue(TEXT("Tom is in the house"), Story()->GetGuest() && Story()->GetGuest()->GetActorLocation().X > 0.0);
		PlaceEllen(2.75, 2.8);
	});
	const auto Goal = [&Script](const TCHAR* Words, double Limit = 40.0)
	{
		Script.Until(Words, Limit, [What = FString(Words)] { return Screen()->GetObjective().ToString().Contains(What); });
	};
	Goal(TEXT("kitchen"));
	Script.Do([] { PlaceEllen(4.0, 7.6); });
	Goal(TEXT("bedroom"));
	Script.Do([] { PlaceEllen(5.75, 4.4); });
	Script.Until(TEXT("Tom finds the switch"), 25.0, [] { return Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn(); });
	Script.Do([] { PlaceEllen(8.6, 2.6); });
	Choose(Script, TEXT("is she alone"), false);
	Goal(TEXT("laundry"));
	Script.Do([this] { TestFalse(TEXT("Tom can keep the closet shut"), Find<ADoorActor>(TEXT("Door_Closet"))->IsOpen()); });
	Script.Do([] { PlaceEllen(5.75, 6.9); });
	Goal(TEXT("flyer"), 60.0);
	Script.Do([] { PlaceEllen(3.4, 7.75); LookAt(FVector(900.0, 340.0, 100.0)); });
	Script.Use<AStoryItem>(TEXT("Flyers"));
	Script.Until(TEXT("Tom sees himself out"), 10.0, [] { return Story()->GetGuest() == nullptr; });
	LockUp(Script);
	Script.Until(TEXT("the realtor writes"), 20.0, [] { return Story()->GetBeat() == EStoryBeat::Realtor; });
	Choose(Script, TEXT("who to ask for help"), true);
	Script.Until(TEXT("the lights go out"), 40.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::PowerCut; });
	Script.Until(TEXT("Tom comes out"), 20.0, [] { return Find<ANightDirector>()->GetVisitor() != nullptr; });
	Script.Do([this]
	{
		const FStoryFacts& Facts = UChapterGame::Get(Story())->Facts;
		TestTrue(TEXT("The game remembers what she said"), Facts.bLetHimIn && !Facts.bSaidAlone && Facts.bCalledPolice);
		TestTrue(FString::Printf(TEXT("And what she found (%d)"), Facts.Clues.Num()), Facts.Clues.Contains(TEXT("Thermostat")) && Facts.Clues.Contains(TEXT("Sandwich")));
		TestFalse(TEXT("The key is gone from the hook"), Find<AStoryItem>(TEXT("KeyOnHook"))->IsShown());
		TestTrue(TEXT("The front door won't open"), Find<ADoorActor>(TEXT("Door_Front"))->bRefuses);
	});
	Script.Use<AStoryItem>(TEXT("KeyByHatch"));
	Script.Do([this] { TestFalse(TEXT("With the key it will"), Find<ADoorActor>(TEXT("Door_Front"))->bRefuses); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChainPlays, "SawHimselfOut.Story.KeepingTheChainOn", LevelTest)
bool FChainPlays::RunTest(const FString&)
{
	FScript Script(*this, EChapterStart::Story, static_cast<int32>(EStoryBeat::Door), 9.f);
	Hurry(Script, 3.f);
	Script.Do([] { PlaceEllen(5.75, 1.6); LookAt(FVector(0.0, 575.0, 130.0)); });
	Script.Until(TEXT("Tom knocks"), 20.0, [] { return Screen()->GetObjective().ToString().Contains(TEXT("Answer")); });
	Script.Use<ADoorActor>(TEXT("Door_Front"), 40.0);
	Choose(Script, TEXT("the chain or not"), false);
	Choose(Script, TEXT("is she alone"), true, 60.0);
	Script.Do([this]
	{
		const double Open = Find<ADoorActor>(TEXT("Door_Front"))->GetOpenAmount();
		TestTrue(FString::Printf(TEXT("The door is only ajar (%.2f)"), Open), Open > 0.05 && Open < 0.3);
		TestTrue(TEXT("He never comes in"), Story()->GetGuest()->GetActorLocation().X < 0.0);
	});
	LockUp(Script);
	Script.Until(TEXT("the realtor writes"), 20.0, [] { return Story()->GetBeat() == EStoryBeat::Realtor; });
	Choose(Script, TEXT("who to ask for help"), false);
	Script.Until(TEXT("the lights go out"), 40.0, [] { return Find<ANightDirector>()->GetPhase() == ENightPhase::PowerCut; });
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivedEnding, "SawHimselfOut.Story.SurvivingEndsWithTheInterview", LevelTest)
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
	Script.Until(TEXT("the tape goes on"), 10.0, [] { return IsLookingThrough(TEXT("TapeCamera")); });
	Script.Until(TEXT("the last page asks what to do next"), 40.0, [] { return Screen()->GetPage() == EMenuPage::Ending; });
	Script.Do([this] { TestTrue(TEXT("She can try again"), Screen()->GetMenuLabels().Contains(TEXT("Try the night again"))); });
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCaughtEnding, "SawHimselfOut.Story.BeingCaughtEndsWithCarol", LevelTest)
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
	Script.Until(TEXT("Carol is on the tape"), 20.0, [] { return IsLookingThrough(TEXT("TapeCamera")); });
	Script.Until(TEXT("the last page asks what to do next"), 40.0, [] { return Screen()->GetPage() == EMenuPage::Ending; });
	Script.Do([Before] { *Before = PlayWorld(); Screen()->PickByLabel(TEXT("Try the night again")); });
	Script.Until(TEXT("the night starts again"), 40.0, [Before] { return PlayWorld() && PlayWorld() != Before->Get() && Story() && Find<ANightDirector>()->GetPhase() >= ENightPhase::PowerCut; });
	return true;
}

#endif
