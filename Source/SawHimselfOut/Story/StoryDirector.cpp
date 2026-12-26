#include "Story/StoryDirector.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Night/SuspenseComponent.h"
#include "Night/VisitorCharacter.h"
#include "Player/EllenCharacter.h"
#include "Player/PhoneComponent.h"
#include "Sound/SoundBase.h"
#include "UI/ChapterHUD.h"
#include "World/BatteryPickup.h"
#include "World/DoorActor.h"
#include "World/HouseSubsystem.h"
#include "World/LampActor.h"
#include "World/StoryItem.h"
#include "World/WeatherActor.h"

#define LOCTEXT_NAMESPACE "Story"

DEFINE_LOG_CATEGORY_STATIC(LogStory, Log, All);

namespace
{
	TAutoConsoleVariable<float> PaceVariable(TEXT("sho.Pace"), 1.f, TEXT("How fast the story talks and waits. 1 is normal. Tests use more."));

	const FText SaysEllen = LOCTEXT("Ellen", "ELLEN"), SaysTom = LOCTEXT("Tom", "TOM"), SaysRuiz = LOCTEXT("Ruiz", "RUIZ"), SaysCarol = LOCTEXT("CarolSays", "CAROL"), SaysDispatcher = LOCTEXT("Dispatcher", "DISPATCHER");
	const FText FromCarol = LOCTEXT("Carol", "Carol Dietz"), FromStranger = LOCTEXT("Unknown", "Unknown number"), FromTom = LOCTEXT("TomText", "Tom Haskell");

	/** Where the packed boxes go, against the back door: plan position in metres. */
	const FVector StackSpots[] = {FVector(2.33, 8.64, 0.0), FVector(2.12, 8.63, 0.342), FVector(1.50, 8.64, 0.684)};
	constexpr int32 BoxCount = UE_ARRAY_COUNT(StackSpots);

	/** Plan metres, as in Tools/house_layout.py, to the world. */
	FVector Plan(double X, double Y, double Z = 0.0)
	{
		return FVector(Y * 100.0, X * 100.0, Z * 100.0);
	}

	constexpr float TomWalk = 150.f;
}

AStoryDirector::AStoryDirector()
{
	PrimaryActorTick.bCanEverTick = true;
}

// Steps

void AStoryDirector::Add(TFunction<void()> Start, TFunction<bool(float)> IsOver)
{
	Queue.Insert({MoveTemp(Start), MoveTemp(IsOver)}, InsertAt++);
}

void AStoryDirector::Do(TFunction<void()> Now)
{
	Add(MoveTemp(Now), [](float) { return true; });
}

void AStoryDirector::Wait(float Seconds)
{
	Add([] {}, [Seconds](float Since) { return Since * PaceVariable.GetValueOnGameThread() >= Seconds; });
}

void AStoryDirector::Until(TFunction<bool()> Condition, float AtMost)
{
	Add([] {}, [Condition, AtMost](float Since) { return Condition() || (AtMost > 0.f && Since * PaceVariable.GetValueOnGameThread() > AtMost); });
}

void AStoryDirector::Line(const FText& Speaker, const FText& Text)
{
	const float Seconds = AChapterHUD::GetReadingTime(Text);
	Do([this, Speaker, Text, Seconds]
	{
		UE_LOG(LogStory, Log, TEXT("%s: %s"), Speaker.IsEmpty() ? TEXT("(thought)") : *Speaker.ToString(), *Text.ToString());
		AChapterHUD::ShowLine(GetEllen(), Speaker, Text, Seconds + 0.2f);
	});
	Wait(Seconds + 0.35f);
}

void AStoryDirector::Think(const FText& Text)
{
	Line(FText::GetEmpty(), Text);
}

void AStoryDirector::Text(const FText& From, const FText& Text, float Seconds)
{
	Do([this, From, Text] { GetEllen()->GetPhone()->Receive(From, Text); });
	Wait(Seconds);
}

void AStoryDirector::Reply(const FText& Text, float Seconds)
{
	Do([this, Text] { GetEllen()->GetPhone()->Send(Text); });
	Wait(Seconds);
}

void AStoryDirector::Ask(const FText& First, const FText& Second, TFunction<void(bool)> Answer)
{
	Add([this, First, Second, Answer] { GetHUD()->Ask(First, Second, Answer); }, [this](float) { return !GetHUD()->IsAsking(); });
}

void AStoryDirector::Aim(const FText& NewObjective)
{
	Do([this, NewObjective] { GetHUD()->SetObjective(NewObjective); });
}

void AStoryDirector::Tear(const FText& Stamp, TFunction<void()> InTheDark)
{
	Do([this]
	{
		Night->GetSuspense()->Tear(0.9f);
		GetHUD()->FadeBlack(1.f, 0.35f);
		GetHUD()->SetObjective(FText::GetEmpty());
	});
	Wait(0.9f);
	Do(MoveTemp(InTheDark));
	Do([this, Stamp] { GetHUD()->ShowStamp(Stamp); });
	Wait(1.f);
	Do([this] { GetHUD()->FadeBlack(0.f, 0.8f); });
	Wait(0.6f);
}

void AStoryDirector::GetHerInside()
{
	const auto IsInside = [this] { return GetEllen()->GetActorLocation().X > 45.0; };
	Do([this, IsInside]
	{
		if (!IsInside())
		{
			Aim(LOCTEXT("O.Inside", "Get back inside, out of the rain"));
			Until(IsInside);
			Aim(FText::GetEmpty());
		}
	});
}

void AStoryDirector::Meanwhile(TFunction<bool(float)> Task)
{
	Tasks.Add(MoveTemp(Task));
}

void AStoryDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Game || !GetEllen())
	{
		return;
	}
	// Someone may add a task while another runs.
	TArray<TFunction<bool(float)>> Now = MoveTemp(Tasks);
	Tasks.Reset();
	for (TFunction<bool(float)>& Task : Now)
	{
		if (!Task(DeltaSeconds))
		{
			Tasks.Add(MoveTemp(Task));
		}
	}

	// The night decides when the hunt is over.
	const ENightPhase Phase = Night->GetPhase();
	if (Game->GetStart() == EChapterStart::Story && Phase != PhaseBefore)
	{
		PhaseBefore = Phase;
		if (Phase == ENightPhase::Survived || Phase == ENightPhase::Caught)
		{
			Queue.Reset();
			Tasks.Reset();
			InsertAt = 0;
			bStarted = false;
			Phase == ENightPhase::Survived ? PlaySurvived() : PlayCaught();
		}
	}

	StepSeconds += DeltaSeconds;
	// Quick steps in a row all happen in the same frame.
	for (int32 Guard = 0; Guard < 64 && !Queue.IsEmpty(); ++Guard)
	{
		if (!bStarted)
		{
			bStarted = true;
			StepSeconds = 0.f;
			InsertAt = 1;
			const TFunction<void()> Start = Queue[0].Start;
			Start();
			if (Queue.IsEmpty())
			{
				break;
			}
		}
		const TFunction<bool(float)> IsOver = Queue[0].IsOver;
		if (!IsOver(StepSeconds))
		{
			break;
		}
		Queue.RemoveAt(0);
		bStarted = false;
	}
	InsertAt = Queue.Num();
}

// Finding things

template <typename ActorType>
ActorType* AStoryDirector::Find(const TCHAR* Name) const
{
	for (TActorIterator<ActorType> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(Name))
		{
			return *It;
		}
	}
	UE_LOG(LogStory, Error, TEXT("There is no %s in the level"), Name);
	return nullptr;
}

AStoryItem* AStoryDirector::Item(const TCHAR* Name) const
{
	return Find<AStoryItem>(Name);
}

ADoorActor* AStoryDirector::Door(const TCHAR* Name) const
{
	return Find<ADoorActor>(Name);
}

AEllenCharacter* AStoryDirector::GetEllen() const
{
	return Cast<AEllenCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

AChapterHUD* AStoryDirector::GetHUD() const
{
	return GetWorld()->GetFirstPlayerController()->GetHUD<AChapterHUD>();
}

void AStoryDirector::SetLamp(const TCHAR* Name, bool bOn) const
{
	Find<ALampActor>(Name)->SetSwitchedOn(bOn);
}

void AStoryDirector::Thought(const FText& Text) const
{
	UE_LOG(LogStory, Log, TEXT("(thought) %s"), *Text.ToString());
	AChapterHUD::ShowThought(GetEllen(), Text, AChapterHUD::GetReadingTime(Text));
}

void AStoryDirector::Clue(const TCHAR* Name, const FText& Text)
{
	Game->Facts.Clues.Add(Name);
	Thought(Text);
}

void AStoryDirector::Sound(const TCHAR* Name, const FVector& Where, float Volume, float HowFar) const
{
	UHouseSubsystem::Get(this)->PlaySoundAt(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)), Where, Volume, HowFar);
}

void AStoryDirector::Sound2D(const TCHAR* Name, float Volume) const
{
	UGameplayStatics::PlaySound2D(this, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)), Volume);
}

void AStoryDirector::LookThrough(const TCHAR* CameraTag) const
{
	GetWorld()->GetFirstPlayerController()->SetViewTarget(Find<ACameraActor>(CameraTag));
}

void AStoryDirector::LookThroughHer() const
{
	GetWorld()->GetFirstPlayerController()->SetViewTarget(GetEllen());
}

void AStoryDirector::FreezeEllen(bool bFreeze) const
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	Player->SetIgnoreMoveInput(bFreeze);
	Player->SetIgnoreLookInput(bFreeze);
	bFreeze ? GetEllen()->DisableInput(Player) : GetEllen()->EnableInput(Player);
}

void AStoryDirector::PutEllen(float PlanX, float PlanY, float Yaw) const
{
	GetEllen()->SetActorLocation(Plan(PlanX, PlanY, 0.88), false, nullptr, ETeleportType::TeleportPhysics);
	GetWorld()->GetFirstPlayerController()->SetControlRotation(FRotator(-4.f, Yaw, 0.f));
}

bool AStoryDirector::IsLookingAt(const FVector& Point, float Degrees, float Distance) const
{
	FVector Eyes;
	FRotator View;
	GetWorld()->GetFirstPlayerController()->GetPlayerViewPoint(Eyes, View);
	const FVector To = Point - Eyes;
	if (To.Size() > Distance || (To.GetSafeNormal() | View.Vector()) < FMath::Cos(FMath::DegreesToRadians(Degrees)))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StoryLook), /*bTraceComplex=*/false, GetEllen());
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Point, ECC_Visibility, Params) || FVector::Dist(Hit.ImpactPoint, Point) < 25.0;
}

bool AStoryDirector::IsEllenIn(const TCHAR* Room) const
{
	static const TMap<FString, FBox2D> Rooms = {
		{TEXT("living"), FBox2D(FVector2D(0.0, 0.0), FVector2D(500.0, 500.0))}, {TEXT("kitchen"), FBox2D(FVector2D(500.0, 0.0), FVector2D(900.0, 500.0))},
		{TEXT("hall"), FBox2D(FVector2D(0.0, 500.0), FVector2D(750.0, 650.0))}, {TEXT("utility"), FBox2D(FVector2D(750.0, 500.0), FVector2D(900.0, 650.0))},
		{TEXT("dad"), FBox2D(FVector2D(0.0, 650.0), FVector2D(450.0, 1200.0))}, {TEXT("bathroom"), FBox2D(FVector2D(450.0, 650.0), FVector2D(630.0, 1200.0))},
		{TEXT("ellen"), FBox2D(FVector2D(630.0, 650.0), FVector2D(900.0, 1200.0))}};
	return Rooms[Room].IsInside(FVector2D(GetEllen()->GetActorLocation()));
}

float AStoryDirector::EllenTo(float PlanX, float PlanY) const
{
	return FVector::Dist2D(GetEllen()->GetActorLocation(), Plan(PlanX, PlanY));
}

void AStoryDirector::Reach(EStoryBeat NewBeat)
{
	Do([this, NewBeat]
	{
		UE_LOG(LogStory, Log, TEXT("Beat %d"), static_cast<int32>(NewBeat));
		Beat = NewBeat;
		if (NewBeat > EStoryBeat::Packing)
		{
			Game->ReachCheckpoint(NewBeat);
		}
	});
}

// Starting

void AStoryDirector::BeginPlay()
{
	Super::BeginPlay();
	Game = UChapterGame::Get(this);
	Night = Cast<ANightDirector>(UGameplayStatics::GetActorOfClass(this, ANightDirector::StaticClass()));
	if (!Game || !Night || Game->GetStart() == EChapterStart::FreeRoam)
	{
		Game = nullptr;
		return;
	}
	Night->LetStoryDecide();
	// One frame later, everything else in the level is ready too.
	Do([this]
	{
		Game->ApplyOptions();
		switch (Game->GetStart())
		{
		case EChapterStart::Title:
			PlayTitle();
			return;
		case EChapterStart::Tutorial:
			PlayTutorial();
			return;
		default:
			break;
		}
		const EStoryBeat From = Game->GetBeat();
		SetTheScene(From);
		if (From <= EStoryBeat::Tape) { PlayTape(); }
		if (From <= EStoryBeat::Packing) { PlayPacking(); }
		if (From <= EStoryBeat::Message) { PlayMessage(); }
		if (From <= EStoryBeat::Door) { PlayDoor(); }
		// The tour and the goodbye follow from her choice at the door.
		if (From == EStoryBeat::Tour) { MeetTom(5.6f, 1.2f, 0.f); PlayTour(); PlayGoodbye(); }
		if (From <= EStoryBeat::LockUp) { PlayLockUp(); }
		if (From <= EStoryBeat::Realtor) { PlayRealtor(); }
		PlayHunt();
	});
}

void AStoryDirector::SetTheScene(EStoryBeat From)
{
	Beat = From;
	SetLamp(TEXT("HallLight"), false);
	SetLamp(TEXT("BathroomLight"), false);
	if (From > EStoryBeat::Packing)
	{
		while (BoxesStacked < BoxCount)
		{
			StackBox(BoxesStacked);
		}
	}
	Door(TEXT("Door_Closet"))->SetOpen(true);
	Item(TEXT("KeyOnHook"))->SetShown(From > EStoryBeat::LockUp);
	HallGlow = GetWorld()->SpawnActor<APointLight>(Plan(5.75, 2.6, 2.25), FRotator::ZeroRotator);
	UPointLightComponent* Glow = CastChecked<UPointLightComponent>(HallGlow->GetLightComponent());
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.9f);
	Glow->SetAttenuationRadius(650.f);
	Glow->SetSourceRadius(40.f);
	Glow->SetSpecularScale(0.2f);
	Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.34f));

	// Small things to find. Nothing makes her look.
	Item(TEXT("Sandwich"))->SetUse(LOCTEXT("Look", "Look"), [this] { Clue(TEXT("Sandwich"), LOCTEXT("1.20", "I bought two sandwiches. I'm sure I bought two.")); Item(TEXT("Sandwich"))->ClearUse(); });
	Item(TEXT("Thermostat"))->SetUse(LOCTEXT("Look", "Look"), [this] { Clue(TEXT("Thermostat"), LOCTEXT("1.21", "I turned this off this morning.")); Item(TEXT("Thermostat"))->ClearUse(); });
	Item(TEXT("Blanket"))->SetUse(LOCTEXT("Look", "Look"), [this] { Clue(TEXT("Blanket"), LOCTEXT("1.22", "Dad's old blanket. I thought I packed this.")); Item(TEXT("Blanket"))->ClearUse(); });
	Item(TEXT("HallPortrait"))->SetUse(LOCTEXT("LookPhoto", "Look at the photo"), [this] { Thought(LOCTEXT("1.24", "He kept saying the house was noisy. I told him all old houses are noisy.")); });
	Item(TEXT("Fridge"))->SetUse(LOCTEXT("ReadNotes", "Read Carol's notes"), [this]
	{
		GetHUD()->ShowNote(LOCTEXT("1.25", "BUYERS\n\nTom Haskell, Columbus.\nSerious!! Wife, 2 kids.\nWill confirm day.\n\nEllen cell 555-0142"));
	});
	if (From >= EStoryBeat::Realtor)
	{
		return;
	}
	// Dad's closet opens again a moment after she shuts it. Tom will know how to keep it shut.
	Meanwhile([this, Shut = 0.f, bSaid = false](float Delta) mutable
	{
		if (Beat == EStoryBeat::Tour || Beat >= EStoryBeat::Realtor)
		{
			return true;
		}
		ADoorActor* Closet = Door(TEXT("Door_Closet"));
		Shut = Closet->IsOpen() ? 0.f : Shut + Delta;
		if (Shut > 2.4f)
		{
			Closet->SetOpen(true);
			if (!bSaid && IsEllenIn(TEXT("dad")))
			{
				bSaid = true;
				Thought(LOCTEXT("1.23", "It never stays shut. It never has."));
			}
		}
		return false;
	});
	// Things she remarks on once, if she happens to do them.
	Meanwhile([this](float) mutable
	{
		if (EllenTo(5.75f, 5.2f) > 45.f || Night->GetPhase() != ENightPhase::Evening || Tom)
		{
			return Beat >= EStoryBeat::Realtor;
		}
		Thought(LOCTEXT("1.04", "Still there. I used to jump over that one."));
		return true;
	});
	Meanwhile([this](float)
	{
		if (!Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn() || !IsEllenIn(TEXT("dad")) || Tom)
		{
			return Beat >= EStoryBeat::Door;
		}
		Thought(LOCTEXT("1.05", "Behind the door. Who puts a switch behind the door?"));
		return true;
	});
	Meanwhile([this, Stared = 0.f](float Delta) mutable
	{
		const FVector Window = Plan(2.5, 0.0, 1.5);
		Stared = IsLookingAt(Window, 14.f, 260.f) ? Stared + Delta : 0.f;
		if (Stared < 1.2f || Tom)
		{
			return Beat >= EStoryBeat::Realtor;
		}
		Thought(LOCTEXT("1.03", "He screwed the storm windows shut every October. Every single one."));
		return true;
	});
}

// The title screen

void AStoryDirector::PlayTitle()
{
	Do([this]
	{
		LookThrough(TEXT("TitleCamera"));
		FreezeEllen(true);
		PutEllen(2.75f, 3.4f, 90.f);
		SetLamp(TEXT("HallLight"), false);
		GetHUD()->SetBlack(1.f);
		GetHUD()->FadeBlack(0.f, 2.5f);
		GetHUD()->OpenMenu(EMenuPage::Title);
		Night->GetSuspense()->SetTape(0.30f);
		Night->GetSuspense()->SetMood(EMood::Title);
	});
	// Wait long enough and somebody is in the window. Look again and he isn't.
	Meanwhile([this, Next = 14.f, bThere = false](float Delta) mutable
	{
		Next -= Delta;
		if (Next <= 0.f)
		{
			bThere = !bThere;
			Next = bThere ? 7.f : FMath::FRandRange(16.f, 30.f);
			if (bThere)
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Tom = GetWorld()->SpawnActor<AVisitorCharacter>(Plan(2.35, 0.95, 0.92), FRotator(0.f, 180.f, 0.f), Params);
			}
			else if (Tom)
			{
				Tom->Destroy();
				Tom = nullptr;
			}
		}
		return false;
	});
}

// The tutorial

void AStoryDirector::PlayTutorial()
{
	Do([this]
	{
		SetLamp(TEXT("HallLight"), true);
		PutEllen(2.75f, 3.4f, 90.f);
		GetHUD()->SetBlack(1.f);
		GetHUD()->FadeBlack(0.f, 1.2f);
		GetEllen()->GetPhone()->SetSilenced(false);
	});
	Wait(1.f);
	struct FSeen { FRotator View = FRotator::ZeroRotator; FVector Place = FVector::ZeroVector; double Turned = 0.0, Walked = 0.0; };
	const TSharedRef<FSeen> Seen = MakeShared<FSeen>();
	const auto Measure = [this, Seen]
	{
		const FRotator View = GetEllen()->GetControlRotation();
		const FVector Place = GetEllen()->GetActorLocation();
		Seen->Turned += FMath::Abs(FRotator::NormalizeAxis(View.Yaw - Seen->View.Yaw));
		Seen->Walked += FMath::Min(FVector::Dist2D(Place, Seen->Place), 50.0);
		Seen->View = View;
		Seen->Place = Place;
	};
	const auto Reset = [this, Seen] { *Seen = {GetEllen()->GetControlRotation(), GetEllen()->GetActorLocation(), 0.0, 0.0}; };
	const auto Good = [this] { Do([this] { Sound2D(TEXT("Menu_Pick"), 0.5f); }); Wait(0.5f); };

	Do(Reset);
	Aim(LOCTEXT("T.Look", "Move the mouse to look around"));
	Until([Seen, Measure] { Measure(); return Seen->Turned > 110.0; });
	Good();
	Do(Reset);
	Aim(LOCTEXT("T.Walk", "Walk with W A S D"));
	Until([Seen, Measure] { Measure(); return Seen->Walked > 250.0; });
	Good();
	Aim(LOCTEXT("T.Use", "Put the dot on the lamp by the sofa and press E to turn it off"));
	Until([this] { return !Find<ALampActor>(TEXT("LivingLamp"))->IsSwitchedOn(); });
	Good();
	Aim(LOCTEXT("T.Light", "Dark. Press F for the flashlight"));
	Until([this] { return GetEllen()->IsFlashlightOn(); });
	Do([this] { GetEllen()->SetBattery(0.2f); });
	Good();
	Aim(LOCTEXT("T.Battery", "It runs down while it is on. Take the spare batteries from the coffee table"));
	Until([this] { return GetEllen()->GetBattery() > 0.5f; });
	Good();
	Do(Reset);
	Aim(LOCTEXT("T.Crouch", "Hold Ctrl and walk. Crouched, you are quieter and harder to see"));
	Until([this, Seen, Measure]
	{
		if (!GetEllen()->IsCrouched())
		{
			Seen->Place = GetEllen()->GetActorLocation();
		}
		Measure();
		return Seen->Walked > 160.0 && GetEllen()->IsCrouched();
	});
	Good();
	Aim(LOCTEXT("T.Lock", "Cross the hall into the bathroom. Close the door and press R to lock it"));
	Until([this] { return Door(TEXT("Door_Bathroom"))->IsLocked(); });
	Good();
	Do([this] { GetEllen()->GetPhone()->Receive(FromCarol, LOCTEXT("T.Carol", "Hi hon!! Is the phone LOUD enough? I can never tell")); });
	Aim(LOCTEXT("T.Phone", "He hears your phone. Hold V to silence it"));
	Until([this] { return GetEllen()->GetPhone()->IsSilenced(); });
	Good();
	Aim(LOCTEXT("T.Beam", "He sees a flashlight from far away, and feels it on his back"));
	Wait(5.5f);
	Aim(LOCTEXT("T.Hear", "Listen for his boots. When the music rises, he is close"));
	Wait(5.5f);
	Aim(LOCTEXT("T.Radio", "The radio in the end bedroom runs on batteries. He always goes to turn it off"));
	Wait(5.5f);
	Aim(LOCTEXT("T.Done", "That's all there is to it. Good luck."));
	Wait(4.f);
	Do([this] { GetHUD()->FadeBlack(1.f, 1.f); });
	Wait(1.2f);
	Do([this] { Game->Begin(EChapterStart::Title); });
}

// Beat 0: the tape

void AStoryDirector::PlayTape()
{
	Do([this]
	{
		FreezeEllen(true);
		LookThrough(TEXT("TapeCamera"));
		GetHUD()->SetTapeOnly(true);
		GetHUD()->SetBlack(1.f);
		GetHUD()->FadeBlack(0.f, 1.8f);
		GetHUD()->ShowStamp(LOCTEXT("S.Tape", "SAT OCT 15 2011\n10:12 AM"), 30.f);
		Night->GetSuspense()->SetTape(1.f);
		Find<AWeatherActor>(TEXT("Weather"))->SetMuted(true);
		Sound2D(TEXT("Tape_Tear"), 0.5f);
		TapeSound = UGameplayStatics::SpawnSound2D(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Tape_Hiss.Tape_Hiss")), 0.6f);
	});
	Wait(2.2f);
	Line(SaysRuiz, LOCTEXT("0.01", "Tape one. Saturday the fifteenth."));
	Wait(0.8f);
	Line(SaysRuiz, LOCTEXT("0.02", "Take your time. There's no wrong place to start."));
	Wait(2.f);
	Line(SaysRuiz, LOCTEXT("0.03", "Actually, start with the text message."));
	Tear(LOCTEXT("S.Packing", "FRI OCT 14 2011\n6:40 PM"), [this] { EndTape(); PutEllen(2.75f, 3.4f, 90.f); });
}

void AStoryDirector::EndTape()
{
	GetHUD()->SetTapeOnly(false);
	Night->GetSuspense()->SetTape(0.12f);
	Find<AWeatherActor>(TEXT("Weather"))->SetMuted(false);
	if (TapeSound)
	{
		TapeSound->FadeOut(0.4f, 0.f);
	}
	LookThroughHer();
	FreezeEllen(false);
}

// Beat 1: packing

void AStoryDirector::StackBox(int32 Index)
{
	AStoryItem* Box = Item(*FString::Printf(TEXT("PackingBox%d"), Index + 1));
	Box->SetActorLocationAndRotation(Plan(StackSpots[Index].X, StackSpots[Index].Y, StackSpots[Index].Z), FRotator(0.f, Index % 2 ? 90.f : -90.f, 0.f));
	Box->ClearUse();
	++BoxesStacked;
}

void AStoryDirector::OfferBox()
{
	for (int32 i = 0; i < BoxCount; ++i)
	{
		AStoryItem* Box = Item(*FString::Printf(TEXT("PackingBox%d"), i + 1));
		if (Box->ActorHasTag(TEXT("Stacked")))
		{
			continue;
		}
		Box->SetUse(LOCTEXT("PickUp", "Pick up"), [this, Box]
		{
			if (Carried)
			{
				return;
			}
			Carried = Box;
			Box->ClearUse();
			Box->SetCarried(GetEllen()->GetCamera());
			GetEllen()->SetFlashlight(false);
			GetEllen()->SetCarrying(true);
			Sound(TEXT("Box_Lift"), GetEllen()->GetActorLocation(), 0.7f);
			Item(TEXT("BoxPlace"))->SetUse(LOCTEXT("PutDown", "Put it down"), [this, Box]
			{
				Item(TEXT("BoxPlace"))->ClearUse();
				Box->SetCarried(nullptr);
				Box->Tags.Add(TEXT("Stacked"));
				const FVector Spot = StackSpots[BoxesStacked];
				Box->SetActorLocationAndRotation(Plan(Spot.X, Spot.Y, Spot.Z), FRotator(0.f, BoxesStacked % 2 ? 90.f : -90.f, 0.f));
				++BoxesStacked;
				Carried = nullptr;
				GetEllen()->SetCarrying(false);
				Sound(TEXT("Box_Drop"), Box->GetActorLocation(), 0.8f);
				AimAtBoxes();
				OfferBox();
			});
		});
	}
}

void AStoryDirector::AimAtBoxes()
{
	GetHUD()->SetObjective(BoxesStacked >= BoxCount ? FText::GetEmpty()
		: FText::Format(LOCTEXT("O.Pack", "Finish packing: carry the boxes to the back door in the kitchen   {0}/{1}"), BoxesStacked, BoxCount));
}

void AStoryDirector::PlayPacking()
{
	Reach(EStoryBeat::Packing);
	Do([this]
	{
		LookThroughHer();
		Night->GetSuspense()->SetTape(0.12f);
	});
	Think(LOCTEXT("1.01", "Three more boxes. Then it's just a house."));
	Do([this] { AimAtBoxes(); OfferBox(); });
	Until([this] { return BoxesStacked >= 1; });
	Think(LOCTEXT("1.02", "Back door's fine for these. Nobody's using it."));
	Wait(3.f);
	Text(FromCarol, LOCTEXT("1.10", "Hi hon!! How's the packing"), 3.4f);
	Text(FromCarol, LOCTEXT("1.11", "Left my notes on the fridge w/ buyer names + times. DON'T throw out"), 3.4f);
	Text(FromCarol, LOCTEXT("1.12", "Also is the water heater gas or electric"), 3.f);
	Think(LOCTEXT("1.13", "This thing never shuts up."));
	Until([this] { return GetEllen()->GetPhone()->IsSilenced(); }, 14.f);
	Do([this]
	{
		if (!GetEllen()->GetPhone()->IsSilenced())
		{
			return;
		}
		Wait(1.f);
		Think(LOCTEXT("1.14", "Better leave it on, actually. Movers might call."));
		Do([this] { GetEllen()->GetPhone()->SetSilenced(false); });
	});
	Until([this] { return BoxesStacked >= BoxCount; });
	Wait(1.5f);
}

// Beat 2: the text

void AStoryDirector::PlayMessage()
{
	Reach(EStoryBeat::Message);
	Do([this] { GetHUD()->ShowStamp(LOCTEXT("S.Message", "FRI OCT 14 2011\n7:25 PM")); });
	Wait(1.5f);
	Text(FromStranger, LOCTEXT("2.01", "Hello, this is Tom Haskell. Carol gave me your number for the house on Larch Road"), 5.f);
	Text(FromStranger, LOCTEXT("2.02", "I am sorry for the short notice. Could I come and see it tonight"), 3.f);
	Ask(LOCTEXT("2.10", "Sure, tonight works. It's a bit of a mess."), LOCTEXT("2.20", "Sorry, tonight's not good. Tomorrow?"), [this](bool bYes) { Game->Facts.bAgreedTonight = bYes; });
	Do([this]
	{
		const bool bYes = Game->Facts.bAgreedTonight;
		Reply(bYes ? LOCTEXT("2.10", "Sure, tonight works. It's a bit of a mess.") : LOCTEXT("2.20", "Sorry, tonight's not good. Tomorrow?"), 3.f);
		Text(FromTom, bYes ? LOCTEXT("2.11", "That is no trouble. Thank you Ellen") : LOCTEXT("2.21", "I understand Ellen. I am already on your road though. I will only be a minute"), 4.5f);
	});
	Think(LOCTEXT("2.30", "I don't think I told him my name. ...Carol must have."));
	Wait(5.f);
}

// Beat 3: the door

void AStoryDirector::MeetTom(float PlanX, float PlanY, float Yaw)
{
	Do([this, PlanX, PlanY, Yaw]
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Tom = GetWorld()->SpawnActor<AVisitorCharacter>(Plan(PlanX, PlanY, 0.92), FRotator(0.f, Yaw, 0.f), Params);
		Tom->SetMasked(false);
		// Polite people don't shove each other in a doorway.
		Tom->GetCapsuleComponent()->IgnoreActorWhenMoving(GetEllen(), true);
		GetEllen()->MoveIgnoreActorAdd(Tom);
		Night->GetSuspense()->SetVisitor(Tom);
	});
}

void AStoryDirector::PlayDoor()
{
	Reach(EStoryBeat::Door);
	GetHerInside();
	Do([this]
	{
		GetHUD()->ShowStamp(LOCTEXT("S.Door", "FRI OCT 14 2011\n7:50 PM"));
		SetLamp(TEXT("PorchLight"), true);
		Door(TEXT("Door_Front"))->SetOpen(false);
		// Nobody can open it and find an empty porch before he knocks.
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("Answer", "Answer the door"), [] {});
	});
	Wait(1.4f);
	MeetTom(5.75f, -0.85f, 0.f);
	const TSharedRef<int32> Answer = MakeShared<int32>(-1);
	Do([this, Answer]
	{
		Meanwhile([this, Answer, Next = 0.f](float Delta) mutable
		{
			if (*Answer >= 0)
			{
				return true;
			}
			Next -= Delta;
			if (Next <= 0.f)
			{
				Next = 13.f;
				Sound(TEXT("Knock_Slow"), Plan(5.75, -0.1, 1.3), 1.f, 2600.f);
			}
			return false;
		});
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("Answer", "Answer the door"), [this, Answer]
		{
			GetHUD()->Ask(LOCTEXT("OpenIt", "Open the door"), LOCTEXT("ChainIt", "Keep the chain on"), [Answer](bool bOpen) { *Answer = bOpen ? 1 : 0; });
		});
	});
	Wait(3.4f);
	Aim(LOCTEXT("O.Answer", "Answer the front door"));
	Think(LOCTEXT("NoLights", "I didn't see any headlights."));
	Until([Answer] { return *Answer >= 0; });
	Do([this, Answer]
	{
		Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
		GetHUD()->SetObjective(FText::GetEmpty());
		Game->Facts.bLetHimIn = *Answer == 1;
		Night->GetSuspense()->SetMood(EMood::Visit);
		if (*Answer == 1)
		{
			PlayDoorOpened();
			PlayTour();
			PlayGoodbye();
		}
		else
		{
			PlayDoorOnChain();
		}
	});
}

void AStoryDirector::PlayDoorOpened()
{
	Do([this] { Door(TEXT("Door_Front"))->SetOpen(true); Tom->Face(GetEllen()); });
	Wait(1.2f);
	Line(SaysTom, LOCTEXT("3.01", "Evening. You must be Ellen. Tom."));
	Line(SaysEllen, LOCTEXT("3.02", "Hi. Did you walk up?"));
	Line(SaysTom, LOCTEXT("3.03", "Left the car down at the gate. Your drive's about washed out."));
	Do([this] { Tom->WalkTo(Plan(5.65, 1.05), TomWalk); });
	Until([this] { return Tom->HasArrived(); }, 6.f);
	Do([this] { Door(TEXT("Door_Front"))->SetOpen(false); Tom->Face(GetEllen()); });
	Line(SaysTom, LOCTEXT("3.04", "I'll take my boots off. I don't want to track anything in."));
	Do([this] { Tom->SetBoots(false); Item(TEXT("TomsBoots"))->SetShown(true); });
}

void AStoryDirector::PlayAlone()
{
	Ask(LOCTEXT("4.40", "Just me. Last night in the place."), LOCTEXT("4.50", "No, my brother's on his way."), [this](bool bAlone) { Game->Facts.bSaidAlone = bAlone; });
	Do([this]
	{
		const bool bAlone = Game->Facts.bSaidAlone;
		Line(SaysEllen, bAlone ? LOCTEXT("4.40", "Just me. Last night in the place.") : LOCTEXT("4.50", "No, my brother's on his way."));
		Line(SaysTom, bAlone ? LOCTEXT("4.41", "Well. It's a good house to be quiet in.") : LOCTEXT("4.51", "That's good. I didn't know you had a brother."));
	});
}

void AStoryDirector::PlayDoorOnChain()
{
	const TSharedRef<bool> bDone = MakeShared<bool>(false);
	Do([this, bDone]
	{
		Sound(TEXT("Door_Chain"), Plan(6.1, 0.05, 1.2), 0.8f);
		Item(TEXT("DoorChain"))->SetShown(true);
		Door(TEXT("Door_Front"))->SetAjar(0.17f);
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("OnChain", "It's on the chain"), [] {});
		Tom->WalkTo(Plan(5.45, -0.62), 90.f);
		Tom->Face(GetEllen());
		Meanwhile([this, bDone, Stared = 0.f](float Delta) mutable
		{
			if (*bDone || !Tom)
			{
				return true;
			}
			Stared = IsLookingAt(Tom->GetEyes(), 13.f, 300.f) ? Stared + Delta : Stared;
			return false;
		});
	});
	Wait(1.f);
	Line(SaysTom, LOCTEXT("3.10", "Evening. Ellen? It's Tom."));
	Line(SaysEllen, LOCTEXT("3.11", "Hi. I'm sorry, it's just late, and I'm not really set up for this."));
	Line(SaysTom, LOCTEXT("3.12", "No, no. You're right to be careful."));
	Line(SaysTom, LOCTEXT("3.13", "Could I ask one thing? House this age, it'd have a crawlspace."));
	Line(SaysEllen, LOCTEXT("3.14", "I think so, yeah. I've never been down there."));
	Line(SaysTom, LOCTEXT("3.15", "No. Cold, I'd think."));
	Do([this] { if (IsLookingAt(Tom->GetEyes(), 25.f, 400.f)) { Clue(TEXT("Dry"), LOCTEXT("3.18", "He's not even wet.")); Wait(2.6f); } });
	Line(SaysTom, LOCTEXT("3.16", "You all right out here on your own?"));
	PlayAlone();
	Line(SaysTom, LOCTEXT("3.17", "I'll let you get on. Goodnight, Ellen."));
	Do([this, bDone]
	{
		*bDone = true;
		Door(TEXT("Door_Front"))->SetOpen(false);
		Item(TEXT("DoorChain"))->SetShown(false);
		Tom->Face(nullptr);
		Tom->WalkTo(Plan(4.3, -1.5), TomWalk);
	});
	Wait(3.f);
	Do([this]
	{
		Tom->Destroy();
		Tom = nullptr;
		Night->GetSuspense()->SetMood(EMood::Quiet);
		Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
	});
	Think(LOCTEXT("5.10", "That was rude. Was that rude?"));
	Wait(4.f);
	Do([this] { Sound(TEXT("Knock_Below"), Plan(3.4, 6.4, -0.3), 1.f, 2600.f); });
	Wait(4.5f);
	Think(LOCTEXT("5.11", "Pipes."));
}

// Beat 4: the tour

void AStoryDirector::PlayTour()
{
	Reach(EStoryBeat::Tour);
	const auto GoWith = [this](const FText& Goal, TFunction<bool()> Arrived)
	{
		Aim(Goal);
		Do([this] { Tom->Follow(GetEllen(), 175.f, 205.f); });
		Until(Arrived);
		Do([this] { GetHUD()->SetObjective(FText::GetEmpty()); });
	};
	const auto StandAt = [this](double X, double Y, const FVector& Look)
	{
		Do([this, X, Y] { Tom->Face(nullptr); Tom->WalkTo(Plan(X, Y), TomWalk); });
		Until([this] { return Tom->HasArrived(); }, 7.f);
		Do([this, Look] { Tom->Face(Look); });
		Wait(0.8f);
	};
	Do([this]
	{
		if (Game->GetBeat() == EStoryBeat::Tour && !Item(TEXT("TomsBoots"))->IsShown())
		{
			// Picked up from a saved game.
			PutEllen(5.75f, 3.0f, 180.f);
			Tom->SetBoots(false);
			Tom->Face(GetEllen());
			Item(TEXT("TomsBoots"))->SetShown(true);
			Night->GetSuspense()->SetMood(EMood::Visit);
		}
		// His coat, if she ever really looks at it.
		Meanwhile([this, Stared = 0.f](float Delta) mutable
		{
			if (!Tom || Night->GetPhase() != ENightPhase::Evening)
			{
				return true;
			}
			Stared = IsLookingAt(Tom->GetActorLocation() + FVector(0, 0, 25), 11.f, 330.f) && GetHUD()->GetThought().IsEmpty() ? Stared + Delta : 0.f;
			if (Stared < 1.3f)
			{
				return false;
			}
			Clue(TEXT("Dry"), LOCTEXT("4.01", "It's pouring. His coat's dry."));
			return true;
		});
	});

	GoWith(LOCTEXT("O.Living", "Show him the living room"), [this] { return IsEllenIn(TEXT("living")); });
	StandAt(3.95, 3.35, Plan(3.05, 3.95));
	Line(SaysTom, LOCTEXT("4.10", "Your dad had his chair here. Facing that way."));
	Line(SaysEllen, LOCTEXT("4.11", "...Yeah. How did you know?"));
	Line(SaysTom, LOCTEXT("4.12", "Marks on the floor."));

	GoWith(LOCTEXT("O.Kitchen", "Show him the kitchen"), [this] { return IsEllenIn(TEXT("kitchen")); });
	StandAt(4.2, 5.75, Plan(1.6, 8.6));
	Line(SaysTom, LOCTEXT("4.15", "These all going tomorrow?"));
	Line(SaysEllen, LOCTEXT("4.16", "Movers come at nine."));
	Line(SaysTom, LOCTEXT("4.17", "Nine. That's early."));

	GoWith(LOCTEXT("O.Dad", "Show him the big bedroom, across the hall"), [this] { return IsEllenIn(TEXT("hall")) && EllenTo(5.75f, 2.8f) < 330.f; });
	Do([this]
	{
		if (Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn())
		{
			return;
		}
		Do([this] { Tom->Face(nullptr); Tom->WalkTo(Plan(6.95, 2.25), TomWalk); });
		Until([this] { return Tom->HasArrived(); }, 8.f);
		Do([this]
		{
			Sound(TEXT("Switch"), Plan(6.57, 1.92, 1.15), 0.8f);
			SetLamp(TEXT("HallLight"), true);
			Tom->Face(GetEllen());
		});
		Line(SaysTom, LOCTEXT("4.20", "Funny place for a switch."));
		Do([this]
		{
			if (EllenTo(6.5f, 2.3f) < 420.f)
			{
				Clue(TEXT("Switch"), LOCTEXT("4.21", "It took me years to stop feeling around for that."));
				Wait(3.f);
			}
		});
	});
	GoWith(LOCTEXT("O.Dad", "Show him the big bedroom, across the hall"), [this] { return IsEllenIn(TEXT("dad")); });
	StandAt(10.05, 2.95, Plan(11.1, 3.6));
	Do([this] { Door(TEXT("Door_Closet"))->SetOpen(false); });
	Wait(1.2f);
	Line(SaysTom, LOCTEXT("4.30", "You have to lift it."));
	Line(SaysEllen, LOCTEXT("4.31", "It's never done that for me."));
	Line(SaysTom, LOCTEXT("4.32", "They're all like that, these old doors."));
	Do([this] { Tom->Face(GetEllen()); });
	Line(SaysTom, LOCTEXT("4.33", "You staying out here by yourself tonight?"));
	PlayAlone();

	GoWith(LOCTEXT("O.Laundry", "Show him the laundry, at the end of the hall"), [this] { return EllenTo(5.75f, 7.3f) < 150.f; });
	StandAt(5.75, 5.75, Plan(5.9, 8.2));
	Line(SaysEllen, LOCTEXT("4.60", "And that's laundry. There's a crawlspace under the rug, but you don't want to go down there."));
	Line(SaysTom, LOCTEXT("4.61", "No. Cold, I'd think."));
}

// Beat 5: goodbye

void AStoryDirector::PlayGoodbye()
{
	Do([this] { Tom->Face(nullptr); Tom->WalkTo(Plan(5.7, 1.25), TomWalk); });
	Until([this] { return Tom->HasArrived(); }, 9.f);
	Do([this] { Tom->Face(GetEllen()); });
	Line(SaysTom, LOCTEXT("5.01", "You've been very kind. Would you have one of those flyers? For my wife."));
	Line(SaysEllen, LOCTEXT("5.02", "Sure, they're in the kitchen. One second."));
	const TSharedRef<bool> bTaken = MakeShared<bool>(false);
	Aim(LOCTEXT("O.Flyer", "Get a flyer from the kitchen counter"));
	Do([this, bTaken]
	{
		Item(TEXT("Flyers"))->SetUse(LOCTEXT("TakeFlyer", "Take a flyer"), [this, bTaken]
		{
			*bTaken = true;
			Sound(TEXT("Paper"), GetEllen()->GetActorLocation(), 0.8f);
			Item(TEXT("Flyers"))->ClearUse();
		});
	});
	Until([this, bTaken] { return *bTaken && !IsLookingAt(Tom->GetEyes(), 45.f, 2000.f); });
	Do([this]
	{
		GetHUD()->SetObjective(FText::GetEmpty());
		Tom->Destroy();
		Tom = nullptr;
		Night->GetSuspense()->SetMood(EMood::Quiet);
		Item(TEXT("TomsBoots"))->SetShown(false);
	});
	Wait(0.9f);
	// He stepped over that board every time. This is him going the other way.
	Do([this] { Sound(TEXT("Floor_Creak_1"), Plan(5.75, 5.2), 1.f, 2400.f); });
	Wait(1.7f);
	Do([this] { Door(TEXT("Door_Front"))->SetOpen(true); });
	Wait(2.f);
	Do([this] { Door(TEXT("Door_Front"))->SetOpen(false); });
	Wait(1.6f);
	Line(SaysEllen, LOCTEXT("5.03", "Tom? I've got your..."));
	Until([this] { return IsEllenIn(TEXT("hall")); }, 14.f);
	Wait(0.8f);
	Think(LOCTEXT("5.04", "Okay. Goodnight, then."));
}

void AStoryDirector::PlayLockUp()
{
	Reach(EStoryBeat::LockUp);
	const TSharedRef<int32> Stage = MakeShared<int32>(0);
	GetHerInside();
	Aim(LOCTEXT("O.Lock", "Lock the front door"));
	Do([this, Stage]
	{
		Door(TEXT("Door_Front"))->SetOpen(false);
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("LockIt", "Lock"), [this, Stage]
		{
			*Stage = 1;
			Sound(TEXT("Lock"), Plan(5.4, 0.1, 1.0), 0.9f);
			Sound(TEXT("Keys"), Plan(5.4, 0.1, 1.0), 0.6f);
			Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("Locked", "Locked"), [this] { Sound(TEXT("Door_Rattle"), Plan(5.75, 0.1, 1.0), 0.4f); });
		});
	});
	Until([Stage] { return *Stage >= 1; });
	Aim(LOCTEXT("O.Hang", "Hang the key on the hook by the door"));
	Do([this, Stage]
	{
		Item(TEXT("KeyHook"))->SetUse(LOCTEXT("HangUp", "Hang up the key"), [this, Stage]
		{
			*Stage = 2;
			Item(TEXT("KeyHook"))->ClearUse();
			Item(TEXT("KeyOnHook"))->SetShown(true);
			Sound(TEXT("Keys"), Item(TEXT("KeyOnHook"))->GetActorLocation(), 0.8f);
		});
	});
	Until([Stage] { return *Stage >= 2; });
	Think(LOCTEXT("5.20", "Key on the hook. Yes, Dad."));
	Aim(LOCTEXT("O.Rest", "Lie down for a while, in the end bedroom"));
	Do([this, Stage]
	{
		Item(TEXT("Mattress"))->SetUse(LOCTEXT("LieDown", "Lie down"), [this, Stage] { *Stage = 3; Item(TEXT("Mattress"))->ClearUse(); });
		Meanwhile([this, Stage, Stared = 0.f](float Delta) mutable
		{
			Stared = IsLookingAt(Plan(2.5, 0.0, 1.5), 16.f, 280.f) || IsLookingAt(Plan(9.25, 0.0, 1.5), 16.f, 280.f) ? Stared + Delta : 0.f;
			if (Stared > 1.f)
			{
				Thought(LOCTEXT("5.21", "Can't see a car. Can't see the gate, either."));
				return true;
			}
			return *Stage >= 3;
		});
	});
	Until([Stage] { return *Stage >= 3; });
	Think(LOCTEXT("5.22", "Ten minutes. Then the bathroom boxes."));
	Tear(LOCTEXT("S.Realtor", "FRI OCT 14 2011\n9:20 PM"), [] {});
}

// Beat 6: the realtor

void AStoryDirector::PlayRealtor()
{
	Do([this]
	{
		// By now the house is dark, except for the lamp in the living room and the one she fell asleep beside.
		SetLamp(TEXT("EllenLamp"), true);
		HallGlow->GetLightComponent()->SetIntensity(0.35f);
		for (const TCHAR* Name : {TEXT("DadsLamp"), TEXT("HallLight"), TEXT("KitchenLight"), TEXT("BathroomLight")})
		{
			SetLamp(Name, false);
		}
		for (const TCHAR* Name : {TEXT("Door_Ellen"), TEXT("Door_Bathroom"), TEXT("Door_Dad"), TEXT("Door_Utility")})
		{
			Door(Name)->SetOpen(false);
		}
		Item(TEXT("KeyOnHook"))->SetShown(true);
		Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
		Door(TEXT("Door_Front"))->SetRefusal(true, LOCTEXT("StillLocked", "It's locked. I locked it."));
		LookThroughHer();
		PutEllen(10.1f, 7.75f, -65.f);
		GetEllen()->SetFlashlight(false);
		GetEllen()->GetPhone()->SetSilenced(false);
		if (Game->GetBeat() == EStoryBeat::Realtor && Beat == EStoryBeat::Realtor)
		{
			GetHUD()->SetBlack(1.f);
			GetHUD()->FadeBlack(0.f, 1.5f);
			GetHUD()->ShowStamp(LOCTEXT("S.Realtor", "FRI OCT 14 2011\n9:20 PM"));
		}
	});
	Reach(EStoryBeat::Realtor);
	Wait(2.5f);
	Text(FromCarol, LOCTEXT("6.01", "Sorry so late hon!! Totally forgot to say. Tom Haskell cancelled this afternoon"), 5.f);
	Text(FromCarol, LOCTEXT("6.02", "Wants to try again Thursday if you leave me the key"), 4.f);
	Reply(LOCTEXT("6.03", "He came tonight"), 2.6f);
	Text(FromCarol, LOCTEXT("6.04", "Who did"), 2.f);
	Reply(LOCTEXT("6.05", "Tom"), 3.2f);
	Text(FromCarol, LOCTEXT("6.06", "Ellen I was on the phone with Tom at 8. He's in Columbus"), 4.f);
	Ask(LOCTEXT("Call911", "Call 911"), LOCTEXT("AskCarol", "Ask Carol for help"), [this](bool bCall) { Game->Facts.bCalledPolice = bCall; });
	Do([this]
	{
		const bool bIn = Game->Facts.bLetHimIn;
		if (Game->Facts.bCalledPolice)
		{
			Do([this] { GetEllen()->GetPhone()->Call = LOCTEXT("Calling", "Calling 911"); Sound2D(TEXT("Phone_Dial"), 0.5f); });
			Wait(2.4f);
			Line(SaysDispatcher, LOCTEXT("6.10", "911, what's the address of your emergency?"));
			Line(SaysEllen, LOCTEXT("6.11", "418 Larch Road. A man was here. He said he was somebody else."));
			Line(SaysDispatcher, LOCTEXT("6.12", "Is he in the house now, ma'am?"));
			Line(SaysEllen, bIn ? LOCTEXT("6.13", "No. No, he left. I heard him leave.") : LOCTEXT("6.13b", "He left. I heard him on the porch."));
			Line(SaysDispatcher, LOCTEXT("6.14", "Did you see him leave?"));
			Wait(4.f);
			Line(SaysDispatcher, LOCTEXT("6.15", "Ma'am? Is there a room there with a lock on it?"));
			Line(SaysEllen, LOCTEXT("6.16", "The bathroom."));
			Line(SaysDispatcher, LOCTEXT("6.17", "I have a deputy at the Route 9 crossing. Go in there, lock it, and keep your ph..."));
			Do([this] { GetEllen()->GetPhone()->Call = FText::GetEmpty(); });
		}
		else
		{
			Reply(LOCTEXT("6.20", "Someone was here. He said he was Tom"), 3.f);
			Text(FromCarol, LOCTEXT("6.21", "Is he gone"), 2.f);
			Reply(bIn ? LOCTEXT("6.22", "Yes. I heard the door") : LOCTEXT("6.22b", "Yes. I heard him on the porch"), 2.6f);
			Text(FromCarol, LOCTEXT("6.23", "Did you SEE him go"), 5.f);
			Text(FromCarol, LOCTEXT("6.24", "Ellen lock yourself in the bathroom. I'm calling the sheriff right now"), 4.5f);
		}
	});
	Do([this] { GetEllen()->GetPhone()->Receive(FromTom, LOCTEXT("6.30", "It's not that cold down here")); });
	Wait(2.6f);
}

// Beat 7: the hunt

void AStoryDirector::PlayHunt()
{
	Do([this]
	{
		if (Game->GetBeat() == EStoryBeat::Hunt && Beat == EStoryBeat::Hunt)
		{
			LookThroughHer();
			PutEllen(10.1f, 7.75f, -65.f);
			GetHUD()->SetBlack(1.f);
			GetHUD()->FadeBlack(0.f, 1.f);
			GetHUD()->ShowStamp(LOCTEXT("S.Hunt", "FRI OCT 14 2011\n9:31 PM"));
		}
	});
	Reach(EStoryBeat::Hunt);
	Do([this]
	{
		// A deputy who is already on the road gets here sooner than one Carol has to find.
		Night->HuntSeconds = Game->Facts.bCalledPolice ? 160.f : 195.f;
		Item(TEXT("KeyOnHook"))->SetShown(false);
		Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
		Door(TEXT("Door_Front"))->SetRefusal(true, LOCTEXT("7.01", "The key. It was on the hook. I put it on the hook."));
		HallGlow->SetActorHiddenInGame(true);
		Night->CutPower();
	});
	Until([this] { return Night->GetPhase() == ENightPhase::Hunt; });
	Do([this]
	{
		PhaseBefore = ENightPhase::Hunt;
		Item(TEXT("KeyByHatch"))->SetShown(true);
		Item(TEXT("KeyByHatch"))->SetUse(LOCTEXT("TakeKey", "Take the key"), [this]
		{
			Item(TEXT("KeyByHatch"))->ClearUse();
			Item(TEXT("KeyByHatch"))->SetShown(false);
			Sound(TEXT("Keys"), GetEllen()->GetActorLocation(), 0.5f);
			Door(TEXT("Door_Front"))->SetRefusal(false, FText::GetEmpty());
			Thought(LOCTEXT("GotKey", "He had it with him. The front door. The road."));
		});
		// The windows, for anyone who thinks of them.
		Meanwhile([this, Stared = 0.f](float Delta) mutable
		{
			const bool bWindow = IsLookingAt(Plan(2.5, 0.0, 1.5), 14.f, 200.f) || IsLookingAt(Plan(9.25, 0.0, 1.5), 14.f, 200.f) || IsLookingAt(Plan(9.25, 9.0, 1.5), 14.f, 200.f) || IsLookingAt(Plan(3.6, 9.0, 1.5), 14.f, 200.f);
			Stared = bWindow ? Stared + Delta : 0.f;
			if (Stared > 1.1f && GetHUD()->GetThought().IsEmpty())
			{
				Thought(LOCTEXT("7.03", "Screwed shut. Every October. Every single one."));
				return true;
			}
			return Night->GetPhase() != ENightPhase::Hunt;
		});
		// Down at the end of the drive, somebody can see her.
		Meanwhile([this](float)
		{
			const FVector Here = GetEllen()->GetActorLocation();
			if (Here.X < -2050.0 && FMath::Abs(Here.Y - 575.0) < 700.0 && Night->GetPhase() == ENightPhase::Hunt)
			{
				Thought(LOCTEXT("Gate", "The gate. There's no car at the gate. There never was."));
				Night->HurryHelp(16.f);
				return true;
			}
			return Night->GetPhase() != ENightPhase::Hunt;
		});
	});
	// He texts. If the phone rings, he follows the sound.
	const auto At = [this](float Seconds, TFunction<FText()> Say)
	{
		Until([this, Seconds] { return Night->GetHuntTime() >= Seconds; });
		Do([this, Say]
		{
			if (Night->GetPhase() == ENightPhase::Hunt)
			{
				GetEllen()->GetPhone()->Receive(FromTom, Say());
			}
		});
	};
	At(16.f, [this] { return Game->Facts.bSaidAlone ? LOCTEXT("7.10", "You said it was just you") : LOCTEXT("7.11", "What time does your brother get here"); });
	At(42.f, [this] { return GetEllen()->GetPhone()->IsSilenced() ? LOCTEXT("7.12", "I can't hear your phone Ellen") : LOCTEXT("7.12b", "I like your ringtone Ellen"); });
	At(74.f, [this] { return GetEllen()->IsFlashlightOn() ? LOCTEXT("7.14", "You can put the light out. I know where everything is") : LOCTEXT("7.13", "Your dad never locked that door"); });
	At(112.f, [] { return LOCTEXT("7.15", "He used to talk to me through the floor. He thought I was the pipes"); });
	Until([] { return false; });
}

// The endings

void AStoryDirector::PlaySurvived()
{
	Do([this] { GetHUD()->SetObjective(FText::GetEmpty()); Night->GetSuspense()->SetMood(EMood::Quiet); });
	Tear(LOCTEXT("S.After", "SAT OCT 15 2011\n10:58 AM"), [this]
	{
		FreezeEllen(true);
		LookThrough(TEXT("TapeCamera"));
		GetHUD()->SetTapeOnly(true);
		Night->GetSuspense()->SetTape(1.f);
		Find<AWeatherActor>(TEXT("Weather"))->SetMuted(true);
		TapeSound = UGameplayStatics::SpawnSound2D(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Tape_Hiss.Tape_Hiss")), 0.6f);
	});
	Wait(1.5f);
	Line(SaysRuiz, LOCTEXT("8.01", "We went under the house this morning."));
	Line(SaysRuiz, LOCTEXT("8.02", "There's a bed down there. Cans. A lot of newspapers."));
	Line(SaysEllen, LOCTEXT("8.03", "It's been empty since April. Since Dad died."));
	Wait(1.2f);
	Line(SaysRuiz, LOCTEXT("8.04", "The oldest one's from 2009."));
	Wait(2.5f);
	Do([this]
	{
		const int32 Clues = Game->Facts.Clues.Num();
		Line(SaysEllen, Clues <= 1 ? LOCTEXT("8.10", "I didn't notice anything. He was nice. He was really nice.")
			: Clues <= 3 ? LOCTEXT("8.11", "There were things. I told myself they were nothing.")
			: LOCTEXT("8.12", "I knew. Some part of me knew. And I was polite to him."));
	});
	Wait(1.8f);
	Do([this]
	{
		Night->GetSuspense()->Tear(0.9f);
		GetHUD()->FadeBlack(1.f, 0.2f);
		if (TapeSound) { TapeSound->FadeOut(0.5f, 0.f); }
	});
	Wait(2.f);
	Do([this] { GetHUD()->SetTitle(FText::GetEmpty(), FText::GetEmpty()); GetHUD()->SetTitle(LOCTEXT("Later", "THREE WEEKS LATER"), FText::GetEmpty()); });
	Wait(3.5f);
	Do([this] { Sound2D(TEXT("Phone_Ring"), 0.7f); });
	Wait(1.6f);
	Do([this] { GetHUD()->SetTitle(LOCTEXT("8.20", "This place is warmer"), FromStranger); });
	Wait(5.f);
	ShowEndMenu([this] { return FText::Format(LOCTEXT("EndSurvived", "You made it through the night. Clues found: {0} of 5."), FMath::Min(Game->Facts.Clues.Num(), 5)); });
}

void AStoryDirector::ShowEndMenu(TFunction<FText()> Say)
{
	Do([this, Say]
	{
		GetHUD()->SetTitle(FText::GetEmpty(), FText::GetEmpty());
		GetHUD()->SetTapeOnly(true);
		GetHUD()->SetEndingLine(Say());
		GetHUD()->OpenMenu(EMenuPage::Ending);
		Night->GetSuspense()->SetMood(EMood::Title);
	});
}

void AStoryDirector::PlayCaught()
{
	Do([this]
	{
		FreezeEllen(true);
		GetHUD()->SetObjective(FText::GetEmpty());
		GetHUD()->FadeBlack(1.f, 0.12f);
		Night->GetSuspense()->SetMood(EMood::Quiet);
		GetHUD()->SetTapeOnly(true);
	});
	Wait(1.2f);
	Line(SaysTom, LOCTEXT("9.01", "There you are."));
	Wait(1.f);
	Do([this]
	{
		if (Game->bSawCaughtEnding)
		{
			return;
		}
		Game->bSawCaughtEnding = true;
		Tear(LOCTEXT("S.After", "SAT OCT 15 2011\n10:58 AM"), [this]
		{
			LookThrough(TEXT("TapeCamera"));
			Night->GetSuspense()->SetTape(1.f);
			Find<AWeatherActor>(TEXT("Weather"))->SetMuted(true);
			TapeSound = UGameplayStatics::SpawnSound2D(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Tape_Hiss.Tape_Hiss")), 0.6f);
		});
		Wait(1.5f);
		Line(SaysRuiz, LOCTEXT("9.10", "And after 9:41 she didn't answer."));
		Line(SaysCarol, LOCTEXT("9.11", "No."));
		Line(SaysRuiz, LOCTEXT("9.12", "Nothing since?"));
		Wait(1.f);
		Line(SaysCarol, LOCTEXT("9.13", "I got one this morning. From her phone."));
		Line(SaysRuiz, LOCTEXT("9.14", "What did it say?"));
		Wait(1.8f);
		Line(SaysCarol, LOCTEXT("9.15", "It said the house is off the market."));
		Wait(1.2f);
		Do([this]
		{
			Night->GetSuspense()->Tear(0.8f);
			GetHUD()->FadeBlack(1.f, 0.2f);
			if (TapeSound) { TapeSound->FadeOut(0.5f, 0.f); }
		});
		Wait(1.2f);
	});
	ShowEndMenu([]
	{
		// One thing worth knowing each time, so the next night goes better.
		static int32 Turn = 0;
		const FText Tips[] = {
			LOCTEXT("Tip1", "He feels a flashlight on his back, and sees it from far away. Turn it off when you hear him."),
			LOCTEXT("Tip2", "Silence your phone before he texts. Hold V."),
			LOCTEXT("Tip3", "He hears doors and footsteps. Crouch to move quietly."),
			LOCTEXT("Tip4", "The bathroom door locks from the inside, but it only holds him once."),
			LOCTEXT("Tip5", "The radio still works in the dark, and he can't leave it alone."),
			LOCTEXT("Tip6", "He dropped the front door key where he came out. At the end of the drive, help comes sooner.")};
		return Tips[Turn++ % UE_ARRAY_COUNT(Tips)];
	});
}

#undef LOCTEXT_NAMESPACE
