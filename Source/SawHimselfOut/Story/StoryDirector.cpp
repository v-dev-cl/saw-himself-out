#include "Story/StoryDirector.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Night/DeputyCharacter.h"
#include "Night/RescueScene.h"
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
#include "World/PoliceCarActor.h"
#include "World/StoryItem.h"
#include "World/WeatherActor.h"

#define LOCTEXT_NAMESPACE "Story"

DEFINE_LOG_CATEGORY_STATIC(LogStory, Log, All);

namespace
{
	TAutoConsoleVariable<float> PaceVariable(TEXT("sho.Pace"), 1.f, TEXT("How fast the story talks and waits. 1 is normal. Tests use more."));

	const FText SaysEllen = LOCTEXT("Ellen", "ELLEN"), SaysDanny = LOCTEXT("Danny", "DANNY"), SaysRuiz = LOCTEXT("Ruiz", "RUIZ"), SaysDispatcher = LOCTEXT("Dispatcher", "DISPATCHER"),
		SaysMan = LOCTEXT("Man", "THE MAN");
	const FText FromDanny = LOCTEXT("DannyText", "Danny"), FromMovers = LOCTEXT("Movers", "Buckeye Movers"), FromCounty = LOCTEXT("County", "County 911");

	/** Where the packed boxes go, against the back door: plan position in metres. */
	const FVector StackSpots[] = {FVector(2.33, 8.64, 0.0), FVector(2.12, 8.63, 0.342), FVector(1.50, 8.64, 0.684)};
	constexpr int32 BoxCount = UE_ARRAY_COUNT(StackSpots);

	/** Plan metres, as in Tools/house_layout.py, to the world. */
	FVector Plan(double X, double Y, double Z = 0.0)
	{
		return FVector(Y * 100.0, X * 100.0, Z * 100.0);
	}

	constexpr float RuizWalk = 165.f;
	/** How far a whisper into a phone can be heard. */
	constexpr float WhisperNoise = 330.f;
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
	const TSharedRef<float> Takes = MakeShared<float>(0.f);
	Add([this, Speaker, Text, Takes]
	{
		UE_LOG(LogStory, Log, TEXT("%s: %s"), Speaker.IsEmpty() ? TEXT("(thought)") : *Speaker.ToString(), *Text.ToString());
		*Takes = AChapterHUD::ShowLine(GetEllen(), Speaker, Text, 0.f, Speaker.EqualTo(SaysRuiz) ? GetRuiz() : nullptr);
		if (Speaker.EqualTo(SaysEllen) && Night->IsSomeoneInTheHouse())
		{
			UHouseSubsystem::Get(this)->MakeNoise(GetEllen()->GetActorLocation(), WhisperNoise, GetEllen());
		}
	}, [Takes](float Since) { return Since * PaceVariable.GetValueOnGameThread() >= *Takes + 0.1f; });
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

void AStoryDirector::Later(const FText& Stamp, TFunction<void()> InTheDark, float DarkSeconds)
{
	Do([this]
	{
		GetHUD()->FadeBlack(1.f, 0.8f);
		GetHUD()->SetObjective(FText::GetEmpty());
	});
	Wait(1.f);
	Do(MoveTemp(InTheDark));
	Wait(DarkSeconds);
	Do([this, Stamp] { GetHUD()->ShowStamp(Stamp); GetHUD()->FadeBlack(0.f, 1.2f); });
	Wait(0.8f);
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

void AStoryDirector::Sound(const TCHAR* Name, const FVector& Where, float Volume, float HowFar) const
{
	UHouseSubsystem::Get(this)->PlaySoundAt(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)), Where, Volume, HowFar);
}

void AStoryDirector::Sound2D(const TCHAR* Name, float Volume) const
{
	UGameplayStatics::PlaySound2D(this, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)), Volume);
}

UAudioComponent* AStoryDirector::Loop(const TCHAR* Name, const FVector& Where, float Volume, float HowFar) const
{
	return UGameplayStatics::SpawnSoundAtLocation(this, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)), Where, FRotator::ZeroRotator, Volume, 1.f, 0.f,
		UHouseSubsystem::Get(this)->GetAttenuation(HowFar));
}

void AStoryDirector::LookThrough(const TCHAR* CameraTag, float BlendSeconds) const
{
	GetWorld()->GetFirstPlayerController()->SetViewTargetWithBlend(Find<ACameraActor>(CameraTag), BlendSeconds, VTBlend_Cubic);
}

void AStoryDirector::LookThroughHer(float BlendSeconds) const
{
	GetWorld()->GetFirstPlayerController()->SetViewTargetWithBlend(GetEllen(), BlendSeconds, VTBlend_Cubic);
}

ADeputyCharacter* AStoryDirector::GetRuiz() const
{
	return Officer ? Officer.Get() : Night && Night->GetRescue() ? Night->GetRescue()->GetDeputy(true) : nullptr;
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

bool AStoryDirector::IsLookingAt(const FVector& Point, float Degrees, float Distance, float Slack) const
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
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eyes, Point, ECC_Visibility, Params) || FVector::Dist(Hit.ImpactPoint, Point) < Slack;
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
		if (NewBeat > EStoryBeat::Evening)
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
		if (From <= EStoryBeat::Evening) { PlayEvening(); }
		if (From <= EStoryBeat::Window) { PlayWindow(); }
		if (From <= EStoryBeat::Deputy) { PlayDeputy(); }
		if (From <= EStoryBeat::Glass) { PlayGlass(); }
		PlayHunt();
	});
}

// The house

void AStoryDirector::SetTheScene(EStoryBeat From)
{
	Beat = From;
	SetLamp(TEXT("HallLight"), false);
	SetLamp(TEXT("BathroomLight"), false);
	Door(TEXT("Door_Closet"))->SetOpen(true);
	Door(TEXT("Door_Back"))->SetRefusal(true, LOCTEXT("BackDoor", "The boxes. I'd have to move every one of them."));
	GetEllen()->SetHasFlashlight(From > EStoryBeat::Evening);
	HallGlow = GetWorld()->SpawnActor<APointLight>(Plan(5.75, 2.6, 2.25), FRotator::ZeroRotator);
	UPointLightComponent* Glow = CastChecked<UPointLightComponent>(HallGlow->GetLightComponent());
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.9f);
	Glow->SetAttenuationRadius(650.f);
	Glow->SetSourceRadius(40.f);
	Glow->SetSpecularScale(0.2f);
	Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.34f));
	// The little that comes in through the curtains of her room, once her eyes are used to the dark.
	NightGlow = GetWorld()->SpawnActor<APointLight>(Plan(9.25, 8.45, 1.75), FRotator::ZeroRotator);
	Glow = CastChecked<UPointLightComponent>(NightGlow->GetLightComponent());
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.75f);
	Glow->SetAttenuationRadius(620.f);
	Glow->SetSourceRadius(45.f);
	Glow->SetSpecularScale(0.1f);
	Glow->SetLightColor(FLinearColor(0.42f, 0.60f, 1.f));
	Glow->SetVisibility(false);
	Item(TEXT("HallPortrait"))->SetUse(LOCTEXT("LookPhoto", "Look at the photo"), [this] { Thought(LOCTEXT("1.34", "Hi, Dad.")); });
	WatchHerLook();
	if (From > EStoryBeat::Evening)
	{
		MakeItNight();
	}
	if (From > EStoryBeat::Window)
	{
		BreakWindow();
	}
	if (From >= EStoryBeat::Glass)
	{
		// Ruiz went through every room.
		SetLamp(TEXT("HallLight"), true);
		SetLamp(TEXT("KitchenLight"), true);
		Door(TEXT("Door_Closet"))->SetOpen(true);
		for (const TCHAR* Name : {TEXT("Door_Ellen"), TEXT("Door_Bathroom"), TEXT("Door_Dad"), TEXT("Door_Utility")})
		{
			Door(Name)->SetOpen(true);
		}
	}
}

void AStoryDirector::MakeItNight()
{
	while (BoxesStacked < BoxCount)
	{
		TapeUp(BoxesStacked);
		StackBox(BoxesStacked);
	}
	for (const TCHAR* Name : {TEXT("LivingLamp"), TEXT("DadsLamp"), TEXT("EllenLamp"), TEXT("HallLight"), TEXT("KitchenLight"), TEXT("BathroomLight"), TEXT("PorchLight")})
	{
		SetLamp(Name, false);
	}
	for (const TCHAR* Name : {TEXT("Door_Ellen"), TEXT("Door_Bathroom"), TEXT("Door_Dad"), TEXT("Door_Utility"), TEXT("Door_Front"), TEXT("Door_Closet")})
	{
		// Dad's closet too. It has never once stayed shut.
		Door(Name)->SetOpen(false);
	}
	HallGlow->GetLightComponent()->SetIntensity(0.10f);
	NightGlow->GetLightComponent()->SetVisibility(true);
	Item(TEXT("Pot"))->SetShown(false);
	Item(TEXT("HerBowl"))->SetShown(true);
	Item(TEXT("KitchenTrash"))->SetActorLocationAndRotation(Plan(6.98, -1.02), FRotator(0.f, 40.f, 0.f));
	Item(TEXT("KeyOnHook"))->SetShown(true);
	Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
	if (!bRugTurned)
	{
		bRugTurned = true;
		Item(TEXT("HatchRug"))->AddActorWorldRotation(FRotator(0.f, 180.f, 0.f));
	}
	// Whoever was in her boxes taped them shut again.
	AStoryItem* Again = Item(TEXT("TapeAgain"));
	Again->SetShown(true);
	Again->AttachToActor(Item(TEXT("PackingBox3")), FAttachmentTransformRules(EAttachmentRule::SnapToTarget, false));
	GetEllen()->SetHasFlashlight(true);
	GetEllen()->SetFlashlight(false);
}

void AStoryDirector::BreakWindow()
{
	if (bWindowBroken)
	{
		return;
	}
	bWindowBroken = true;
	// Only out of sight. Nobody climbs through here, and somebody would like you to notice.
	for (const TCHAR* Name : {TEXT("Window_north_1"), TEXT("Trim_north_1_bar"), TEXT("Trim_north_1_post")})
	{
		Find<AActor>(Name)->SetActorHiddenInGame(true);
	}
	Item(TEXT("BrokenPane"))->SetShown(true);
	Item(TEXT("GlassShards"))->SetShown(true);
	WindowRain = Loop(TEXT("Rain_Outside"), Plan(3.6, 9.2, 1.4), 0.55f, 900.f);
}

void AStoryDirector::MakeItDay()
{
	Find<AWeatherActor>(TEXT("Weather"))->SetWeather(EWeather::Clear);
	UHouseSubsystem::Get(this)->SetPower(true);
	UDirectionalLightComponent* Sun = CastChecked<UDirectionalLightComponent>(Find<ADirectionalLight>(TEXT("Moon"))->GetLightComponent());
	Sun->SetWorldRotation(FRotator(-24.f, 38.f, 0.f));
	Sun->SetIntensity(1.9f);
	Sun->SetLightColor(FLinearColor(1.f, 0.90f, 0.76f));
	USkyLightComponent* Sky = Find<ASkyLight>(TEXT("SkyGlow"))->GetLightComponent();
	Sky->SetIntensity(1.5f);
	Sky->SetLightColor(FLinearColor(0.80f, 0.90f, 1.f));
	UExponentialHeightFogComponent* Fog = Find<AExponentialHeightFog>(TEXT("NightFog"))->GetComponent();
	Fog->SetFogInscatteringColor(FLinearColor(0.42f, 0.47f, 0.52f));
	Fog->SetFogDensity(0.03f);
	HallGlow->SetActorHiddenInGame(true);
	NightGlow->SetActorHiddenInGame(true);
	if (WindowRain)
	{
		WindowRain->Stop();
	}
}

void AStoryDirector::ShineDay(float PlanX, float PlanY, float Height, float Candelas) const
{
	UPointLightComponent* Glow = CastChecked<UPointLightComponent>(HallGlow->GetLightComponent());
	HallGlow->SetActorHiddenInGame(false);
	HallGlow->SetActorLocation(Plan(PlanX, PlanY, Height));
	Glow->SetIntensity(Candelas);
	Glow->SetLightColor(FLinearColor(0.90f, 0.95f, 1.f));
}

void AStoryDirector::WatchHerLook()
{
	// Dad's closet opens again a moment after she shuts it. Until the night, that is.
	Meanwhile([this, Shut = 0.f, bSaid = false](float Delta) mutable
	{
		if (Beat > EStoryBeat::Evening)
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
				Thought(LOCTEXT("1.36", "Every single time."));
			}
		}
		return false;
	});
	// Things she remarks on once, if she happens to do them while it is still an ordinary evening.
	const auto Remark = [this](const FText& Text, TFunction<bool(float)> Notices)
	{
		Meanwhile([this, Text, Notices](float Delta)
		{
			if (Beat > EStoryBeat::Evening)
			{
				return true;
			}
			if (!Notices(Delta) || !GetHUD()->GetThought().IsEmpty())
			{
				return false;
			}
			Thought(Text);
			return true;
		});
	};
	Remark(LOCTEXT("1.23", "Still there. I used to jump over that one."), [this](float) { return EllenTo(5.75f, 5.2f) < 45.f; });
	Remark(LOCTEXT("1.28", "Behind the door. Who puts a light switch behind the door?"), [this](float) { return Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn() && IsEllenIn(TEXT("dad")); });
	Remark(LOCTEXT("1.24", "God, it's really coming down."), [this](float) { return GetEllen()->GetActorLocation().X < -70.0; });
	Remark(LOCTEXT("1.33", "He screwed the storm windows shut every October. Every single one."), [this, Stared = 0.f](float Delta) mutable
	{
		Stared = IsLookingAt(Plan(2.5, 0.0, 1.5), 14.f, 260.f) || IsLookingAt(Plan(9.25, 0.0, 1.5), 14.f, 260.f) ? Stared + Delta : 0.f;
		return Stared > 1.2f;
	});

	// Five small things. They only count if she can see them, and nobody says a word until the end.
	const auto Sign = [this](const TCHAR* Name, const FVector& Where, float Degrees, float Distance, float LightAbove, TFunction<bool()> IsWrong)
	{
		Meanwhile([this, Name, Where, Degrees, Distance, LightAbove, IsWrong, Seen = 0.f](float Delta) mutable
		{
			if (Game->Facts.Signs.Contains(Name))
			{
				return true;
			}
			const bool bSees = IsWrong() && GetWorld()->GetFirstPlayerController()->GetViewTarget() == GetEllen() && IsLookingAt(Where, Degrees, Distance, 50.f)
				&& (GetEllen()->IsFlashlightOn() || UHouseSubsystem::Get(this)->IsLitByLamp(Where + FVector(0.0, 0.0, LightAbove), GetEllen()));
			Seen = bSees ? Seen + Delta : 0.f;
			if (Seen < 0.8f)
			{
				return false;
			}
			UE_LOG(LogStory, Log, TEXT("She saw this: %s"), Name);
			Game->Facts.Signs.Add(Name);
			return true;
		});
	};
	Sign(TEXT("Bowls"), Plan(3.58, 8.57, 0.84), 15.f, 190.f, /*over the tap*/ 32.f, [this] { return Item(TEXT("HerBowl"))->IsShown(); });
	Sign(TEXT("Heating"), Plan(5.10, 4.75, 1.41), 11.f, 210.f, 6.f, [] { return true; });
	Sign(TEXT("Closet"), Plan(11.1, 3.67, 1.2), 16.f, 480.f, 6.f, [this] { return Beat > EStoryBeat::Evening && !Door(TEXT("Door_Closet"))->IsOpen(); });
	Sign(TEXT("Rug"), Plan(6.07, 7.95, 0.01), 20.f, 300.f, 6.f, [this] { return bRugTurned && Item(TEXT("HatchRug"))->IsShown(); });
	Sign(TEXT("Tape"), Plan(1.50, 8.64, 1.02), 13.f, 270.f, 6.f, [this] { return Item(TEXT("TapeAgain"))->IsShown(); });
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
	// Wait long enough and the light in the window goes out. Then it's on again.
	Meanwhile([this, Next = 14.f](float Delta) mutable
	{
		Next -= Delta;
		if (Next <= 0.f)
		{
			const bool bOff = Find<ALampActor>(TEXT("LivingLamp"))->IsSwitchedOn();
			SetLamp(TEXT("LivingLamp"), !bOff);
			Next = bOff ? 4.5f : FMath::FRandRange(16.f, 30.f);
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
	Do([this] { GetEllen()->GetPhone()->Receive(FromDanny, LOCTEXT("T.Danny", "Is your ringer on? I can never reach you")); });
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

// What she does with her hands

void AStoryDirector::PickUp(AStoryItem* What, const FVector& Where, const FRotator& Turn)
{
	Carried = What;
	What->ClearUse();
	What->SetCarried(GetEllen()->GetCamera(), Where, Turn);
	GetEllen()->SetFlashlight(false);
	GetEllen()->SetCarrying(true);
}

void AStoryDirector::PutDown(const FVector& Where, const FRotator& Turn)
{
	if (Carried)
	{
		Carried->SetCarried(nullptr);
		Carried->SetActorLocationAndRotation(Where, Turn);
		Carried = nullptr;
	}
	GetEllen()->SetCarrying(false);
}

void AStoryDirector::TapeUp(int32 Index)
{
	AStoryItem* Strip = Item(*FString::Printf(TEXT("Tape%d"), Index + 1));
	Strip->SetShown(true);
	Strip->AttachToActor(Item(*FString::Printf(TEXT("PackingBox%d"), Index + 1)), FAttachmentTransformRules(EAttachmentRule::SnapToTarget, false));
}

void AStoryDirector::StackBox(int32 Index)
{
	AStoryItem* Box = Item(*FString::Printf(TEXT("PackingBox%d"), Index + 1));
	const FVector& Spot = StackSpots[BoxesStacked];
	Box->SetActorLocationAndRotation(Plan(Spot.X, Spot.Y, Spot.Z), FRotator(0.f, BoxesStacked % 2 ? 90.f : -90.f, 0.f));
	Box->Tags.AddUnique(TEXT("Stacked"));
	Box->ClearUse();
	++BoxesStacked;
}

void AStoryDirector::OfferBoxes()
{
	for (int32 i = 0; i < BoxCount; ++i)
	{
		AStoryItem* Box = Item(*FString::Printf(TEXT("PackingBox%d"), i + 1));
		if (Box->ActorHasTag(TEXT("Stacked")))
		{
			continue;
		}
		if (!Box->ActorHasTag(TEXT("Taped")))
		{
			Box->SetUse(LOCTEXT("TapeIt", "Tape it shut"), [this, Box, i]
			{
				Box->Tags.Add(TEXT("Taped"));
				TapeUp(i);
				Sound(TEXT("Tape_Rip"), Box->GetActorLocation(), 0.8f);
				OfferBoxes();
			});
			continue;
		}
		Box->SetUse(LOCTEXT("PickUp", "Pick up"), [this, Box, i]
		{
			if (Carried)
			{
				return;
			}
			PickUp(Box);
			Sound(TEXT("Box_Lift"), GetEllen()->GetActorLocation(), 0.7f);
			Item(TEXT("BoxPlace"))->SetUse(LOCTEXT("PutDown", "Put it down"), [this, Box, i]
			{
				Item(TEXT("BoxPlace"))->ClearUse();
				PutDown(FVector::ZeroVector, FRotator::ZeroRotator);
				StackBox(i);
				Sound(TEXT("Box_Drop"), Box->GetActorLocation(), 0.8f);
				AimAtBoxes();
				OfferBoxes();
			});
		});
	}
}

void AStoryDirector::AimAtBoxes()
{
	GetHUD()->SetObjective(BoxesStacked >= BoxCount ? FText::GetEmpty()
		: FText::Format(LOCTEXT("O.Pack", "Tape up the last boxes and stack them by the back door in the kitchen   {0}/{1}"), BoxesStacked, BoxCount));
}

void AStoryDirector::Chore(const FText& Goal, const TCHAR* ItemName, const FText& Prompt, TFunction<void()> Then)
{
	const TSharedRef<bool> bDone = MakeShared<bool>(false);
	Aim(Goal);
	Do([this, ItemName, Prompt, Then, bDone]
	{
		Item(ItemName)->SetUse(Prompt, [this, ItemName, Then, bDone]
		{
			Item(ItemName)->ClearUse();
			GetHUD()->SetObjective(FText::GetEmpty());
			*bDone = true;
			Then();
		});
	});
	Until([bDone] { return *bDone; });
}

void AStoryDirector::LockUp()
{
	GetHerInside();
	const TSharedRef<bool> bLocked = MakeShared<bool>(false);
	Aim(LOCTEXT("O.Lock", "Lock the front door"));
	Do([this, bLocked]
	{
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("LockIt", "Lock"), [this, bLocked]
		{
			if (GetEllen()->GetActorLocation().X < 20.0)
			{
				return;
			}
			*bLocked = true;
			Door(TEXT("Door_Front"))->SetOpen(false);
			Sound(TEXT("Lock"), Plan(5.4, 0.1, 1.0), 0.9f);
			Sound(TEXT("Keys"), Plan(5.4, 0.1, 1.0), 0.6f);
			Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("Locked", "Locked"), [this] { Sound(TEXT("Door_Rattle"), Plan(5.75, 0.1, 1.0), 0.4f); });
		});
	});
	Until([bLocked] { return *bLocked; });
	Chore(LOCTEXT("O.Hang", "Hang the key on the hook by the door"), TEXT("KeyHook"), LOCTEXT("HangUp", "Hang up the key"), [this]
	{
		Item(TEXT("KeyOnHook"))->SetShown(true);
		Sound(TEXT("Keys"), Item(TEXT("KeyOnHook"))->GetActorLocation(), 0.8f);
	});
}

// Beat 1: an ordinary evening

void AStoryDirector::PlayEvening()
{
	Reach(EStoryBeat::Evening);
	Do([this]
	{
		LookThroughHer();
		PutEllen(2.75f, 3.4f, 150.f);
		Night->GetSuspense()->SetTape(0.12f);
		GetHUD()->SetBlack(1.f);
		GetHUD()->FadeBlack(0.f, 2.f);
		GetHUD()->ShowStamp(LOCTEXT("S.Evening", "FRI OCT 14 2011\n8:10 PM"), 8.f);
		GetEllen()->GetPhone()->Call = LOCTEXT("OnPhone", "Danny");
		AimAtBoxes();
		OfferBoxes();
	});
	Wait(1.6f);
	Line(SaysDanny, LOCTEXT("1.01", "You're not staying there tonight."));
	Line(SaysEllen, LOCTEXT("1.02", "It's one night, Danny. The movers are here at nine."));
	Line(SaysDanny, LOCTEXT("1.03", "There's a motel on Route 9. I'd pay for it."));
	Line(SaysEllen, LOCTEXT("1.04", "I'm fine. I've got soup, and I've got three boxes left."));
	Wait(1.2f);
	Line(SaysDanny, LOCTEXT("1.05", "Is the heat on, at least?"));
	Line(SaysEllen, LOCTEXT("1.06", "I turned it off this morning. I'll wear a sweater."));
	Wait(2.5f);
	Line(SaysDanny, LOCTEXT("1.07", "Does Dad's closet still open by itself?"));
	Line(SaysEllen, LOCTEXT("1.08", "Every single time."));
	Wait(3.f);
	Line(SaysDanny, LOCTEXT("1.09", "He hated that house at the end, you know. He said it kept him up."));
	Line(SaysEllen, LOCTEXT("1.10", "It's an old house. It makes noise."));
	Line(SaysDanny, LOCTEXT("1.11", "That's what I told him."));
	Wait(2.f);
	Line(SaysDanny, LOCTEXT("1.12", "Okay. Call me in the morning?"));
	Line(SaysEllen, LOCTEXT("1.13", "I will. Night, Danny."));
	Do([this] { GetEllen()->GetPhone()->Call = FText::GetEmpty(); Sound2D(TEXT("Menu_Pick"), 0.3f); });
	Until([this] { return BoxesStacked >= BoxCount; });
	Wait(0.6f);
	Think(LOCTEXT("1.20", "That's the last one. A whole house, and it fits in the kitchen."));

	Chore(LOCTEXT("O.Soup", "Put the soup on"), TEXT("Stove"), LOCTEXT("HeatSoup", "Heat up the soup"), [this]
	{
		const FVector Ring = Item(TEXT("Pot"))->GetActorLocation();
		Item(TEXT("Pot"))->SetShown(true);
		Sound(TEXT("Stove_On"), Ring, 0.9f);
		Soup = Loop(TEXT("Soup"), Ring, 0.8f, 700.f);
	});
	Think(LOCTEXT("1.21", "Tomato. Dad's last can."));
	Chore(LOCTEXT("O.Wash", "Start the washer, at the end of the hall"), TEXT("Washer"), LOCTEXT("StartWasher", "Start the washer"), [this]
	{
		Sound(TEXT("Switch"), Item(TEXT("Washer"))->GetActorLocation() + FVector(0, 0, 100), 0.8f);
		Washing = Loop(TEXT("Washer"), Item(TEXT("Washer"))->GetActorLocation() + FVector(0, 0, 60), 0.9f, 1100.f);
	});
	const FVector InArms(52.f, 0.f, -66.f);
	Chore(LOCTEXT("O.Trash", "Take the trash from the kitchen out to the porch"), TEXT("KitchenTrash"), LOCTEXT("PickUp", "Pick up"), [this, InArms]
	{
		PickUp(Item(TEXT("KitchenTrash")), InArms);
		Sound(TEXT("Bag"), GetEllen()->GetActorLocation(), 0.8f);
	});
	Chore(LOCTEXT("O.Trash", "Take the trash from the kitchen out to the porch"), TEXT("TrashPlace"), LOCTEXT("PutDown", "Put it down"), [this]
	{
		PutDown(Plan(6.98, -1.02), FRotator(0.f, 40.f, 0.f));
		Sound(TEXT("Bag"), Plan(6.98, -1.02, 0.2), 0.8f);
	});
	Wait(1.5f);
	Text(FromMovers, LOCTEXT("M.Movers", "Confirming Sat 10/15, 9:00 AM, 418 Larch Rd. Please have all boxes TAPED. Thank you!"), 2.5f);
	Aim(LOCTEXT("O.Phone", "Hold V to silence the phone, or to turn the ringer back on"));
	Until([this] { return GetEllen()->GetPhone()->IsSilenced(); }, 7.f);
	Chore(LOCTEXT("O.Eat", "The soup is hot. Eat something"), TEXT("Pot"), LOCTEXT("Eat", "Eat"), [] {});
	Later(LOCTEXT("S.Ate", "FRI OCT 14 2011\n8:50 PM"), [this]
	{
		if (Soup)
		{
			Soup->FadeOut(0.5f, 0.f);
		}
		Sound2D(TEXT("Bowl"), 0.6f);
		Item(TEXT("Pot"))->SetShown(false);
		PutEllen(4.15f, 6.55f, -16.f);
	}, 2.8f);
	Chore(LOCTEXT("O.Bowl", "Put your bowl in the sink"), TEXT("SinkPlace"), LOCTEXT("LeaveBowl", "Put the bowl in the sink"), [this]
	{
		// Next to the other one.
		Item(TEXT("HerBowl"))->SetShown(true);
		Sound(TEXT("Bowl_Sink"), Item(TEXT("HerBowl"))->GetActorLocation(), 0.9f);
	});
	Wait(2.f);

	LockUp();
	Think(LOCTEXT("1.26", "Key on the hook. Yes, Dad."));
	Think(LOCTEXT("1.27", "If the power goes, I'll want the flashlight. It's in Dad's drawers."));
	Chore(LOCTEXT("O.Drawers", "Get the flashlight from Dad's room"), TEXT("Drawers"), LOCTEXT("TakeLight", "Take the flashlight"), [this]
	{
		Sound(TEXT("Drawer_1"), Item(TEXT("Drawers"))->GetActorLocation() + FVector(0, 0, 90), 0.8f);
		GetEllen()->SetHasFlashlight(true);
	});
	Wait(1.f);
	Aim(LOCTEXT("O.TryLight", "Press F to see if it works"));
	Until([this] { return GetEllen()->IsFlashlightOn(); });
	Aim(FText::GetEmpty());
	Think(LOCTEXT("1.29", "Still works."));
	// An old house. It makes noise.
	Until([this] { return !IsEllenIn(TEXT("utility")); });
	Do([this] { Sound(TEXT("Knock_Below"), Plan(5.95, 7.9, -0.3), 0.4f, 1900.f); });
	Wait(1.8f);
	Do([this]
	{
		bRugTurned = true;
		Item(TEXT("HatchRug"))->AddActorWorldRotation(FRotator(0.f, 180.f, 0.f));
		if (Washing)
		{
			Washing->FadeOut(0.6f, 0.f);
		}
		Sound(TEXT("Washer_Done"), Item(TEXT("Washer"))->GetActorLocation() + FVector(0, 0, 60), 1.f, 2600.f);
	});
	Wait(2.f);
	Think(LOCTEXT("1.30", "Towels are still in the washer."));
	Chore(LOCTEXT("O.Towels", "Get a towel from the washer"), TEXT("Washer"), LOCTEXT("TakeTowel", "Take a towel"), [this] { Sound(TEXT("Lie_Down"), GetEllen()->GetActorLocation(), 0.6f); });
	Chore(LOCTEXT("O.Teeth", "Brush your teeth"), TEXT("Sink"), LOCTEXT("Brush", "Brush your teeth"), [this]
	{
		Sound(TEXT("Brush_Teeth"), Plan(8.4, 6.0, 1.0), 0.9f);
		FreezeEllen(true);
	});
	Wait(4.6f);
	Do([this] { FreezeEllen(false); });
	Think(LOCTEXT("1.31", "Only door in this house that ever locked."));
	Text(FromDanny, LOCTEXT("M.Danny", "Night El. Leave your phone on ok?"), 1.f);
	Chore(LOCTEXT("O.Bed", "Go to bed, in the end bedroom"), TEXT("Mattress"), LOCTEXT("LieDown", "Lie down"), [this]
	{
		Sound(TEXT("Lie_Down"), Plan(10.9, 8.3, 0.3), 0.8f);
		GetHUD()->FadeBlack(1.f, 3.4f);
	});
	Think(LOCTEXT("1.32", "One more night. Then it's just a house."));
	Wait(2.5f);
}

// Beat 2: the window

void AStoryDirector::PlayWindow()
{
	Reach(EStoryBeat::Window);
	Do([this]
	{
		LookThroughHer();
		GetHUD()->SetBlack(1.f);
		GetHUD()->SetObjective(FText::GetEmpty());
		MakeItNight();
		PutEllen(10.05f, 7.72f, -105.f);
		GetWorld()->GetFirstPlayerController()->SetControlRotation(FRotator(4.f, -104.f, 0.f));
		GetEllen()->LieDown(Plan(11.60, 8.30, 0.50));
		Door(TEXT("Door_Front"))->SetRefusal(true, LOCTEXT("2.23", "Locked. The key's on the hook."));
		Item(TEXT("KeyOnHook"))->SetUse(LOCTEXT("TakeKey", "Take the key"), [this]
		{
			Item(TEXT("KeyOnHook"))->ClearUse();
			Item(TEXT("KeyOnHook"))->SetShown(false);
			Sound(TEXT("Keys"), GetEllen()->GetActorLocation(), 0.4f);
			Door(TEXT("Door_Front"))->SetRefusal(false, FText::GetEmpty());
		});
	});
	Wait(3.2f);
	Do([this]
	{
		Sound(TEXT("Glass_Break"), Plan(3.6, 8.8, 1.2), 3.f, 6000.f);
		Sound2D(TEXT("Glass_Break"), 0.22f);
		BreakWindow();
	});
	Wait(1.2f);
	Do([this]
	{
		GetHUD()->FadeBlack(0.f, 1.8f);
		GetHUD()->ShowStamp(LOCTEXT("S.Window", "SAT OCT 15 2011\n2:47 AM"));
		Night->BeginBurglary();
	});
	// Nobody tells her what to do.
	Wait(9.f);
	Ask(LOCTEXT("Call911", "Call 911"), LOCTEXT("TextDanny", "Text Danny"), [this](bool bCall) { Game->Facts.bCalled911 = bCall; });
	const auto HowFar = [this] { return Night->GetVisitor() ? FVector::Dist2D(Night->GetVisitor()->GetActorLocation(), GetEllen()->GetActorLocation()) : 100000.0; };
	Do([this, HowFar]
	{
		if (Game->Facts.bCalled911)
		{
			Do([this] { GetEllen()->GetPhone()->Call = LOCTEXT("Calling", "Calling 911"); Sound2D(TEXT("Phone_Dial"), 0.35f); });
			Wait(2.2f);
			Line(SaysDispatcher, LOCTEXT("2.10", "911. What's the address of your emergency?"));
			Line(SaysEllen, LOCTEXT("2.11", "418 Larch Road. Somebody's in the house. He broke the kitchen window."));
			Line(SaysDispatcher, LOCTEXT("2.12", "Okay. Stay right where you are, and don't hang up."));
			Line(SaysDispatcher, LOCTEXT("2.13", "I have a deputy eleven minutes from you. Is there a door you can lock?"));
			Do([this] { Night->HelpIsComing(135.f); });
			Line(SaysEllen, LOCTEXT("2.14", "The bathroom. I'd have to go out in the hall."));
			Line(SaysDispatcher, LOCTEXT("2.15", "Then only if it's quiet. Don't turn on any lights."));
			Until([HowFar] { return HowFar() < 560.0; }, 30.f);
			Do([this, HowFar]
			{
				if (HowFar() < 700.0)
				{
					Think(LOCTEXT("2.16", "He's coming this way."));
				}
				Do([this] { GetEllen()->GetPhone()->Call = FText::GetEmpty(); });
			});
		}
		else
		{
			Reply(LOCTEXT("M.In", "Someones in the house. Call 911. Dont call me"), 5.f);
			Text(FromDanny, LOCTEXT("M.What", "What??"), 3.f);
			Text(FromDanny, LOCTEXT("M.Coming", "They're sending somebody. Hide and stay quiet"), 2.f);
			Do([this] { Night->HelpIsComing(165.f); });
		}
	});
	// The worst moment for a phone to ring.
	Until([this] { return Night->GetHuntTime() > Night->HuntSeconds - 70.f; });
	Do([this]
	{
		if (Night->GetPhase() == ENightPhase::Burglary)
		{
			GetEllen()->GetPhone()->Receive(Game->Facts.bCalled911 ? FromCounty : FromDanny, Game->Facts.bCalled911 ? LOCTEXT("M.Missed", "Missed call") : LOCTEXT("M.Ok", "El??"));
		}
	});
	Until([this] { return Night->GetPhase() == ENightPhase::Visit; });
}

// Beat 3: the deputy

void AStoryDirector::PlayDeputy()
{
	Do([this]
	{
		if (Night->GetPhase() == ENightPhase::Visit)
		{
			return;
		}
		// Picked up from a saved game.
		LookThroughHer();
		PutEllen(9.3f, 5.35f, -90.f);
		Door(TEXT("Door_Bathroom"))->SetLocked(true);
		GetHUD()->SetBlack(1.f);
		GetHUD()->FadeBlack(0.f, 1.5f);
		Door(TEXT("Door_Front"))->SetRefusal(true, LOCTEXT("2.23", "Locked. The key's on the hook."));
		Night->BeginVisit();
	});
	Reach(EStoryBeat::Deputy);
	Do([this]
	{
		GetHUD()->ShowStamp(LOCTEXT("S.Deputy", "SAT OCT 15 2011\n3:02 AM"));
		GetEllen()->GetPhone()->Call = FText::GetEmpty();
		Item(TEXT("KeyOnHook"))->ClearUse();
	});
	Wait(5.5f);
	Think(LOCTEXT("2.21", "It's so quiet."));
	Until([this] { return Night->GetRescue()->IsVisiting(); });
	const auto HowFar = [this] { return FVector::Dist2D(GetRuiz()->GetActorLocation(), GetEllen()->GetActorLocation()); };
	const auto GoTo = [this, HowFar](double X, double Y, const FVector& Look, float WaitForHer = 9.f)
	{
		Do([this, X, Y] { GetRuiz()->Face(nullptr); GetRuiz()->WalkTo(Plan(X, Y), RuizWalk); });
		Wait(0.3f);
		Until([this] { return GetRuiz()->HasArrived(); }, 14.f);
		Do([this, Look] { GetRuiz()->Face(Look); });
		Until([HowFar] { return HowFar() < 520.0; }, WaitForHer);
		Wait(0.5f);
	};
	Do([this]
	{
		// Nobody shoves anybody in a doorway.
		GetRuiz()->GetCapsuleComponent()->IgnoreActorWhenMoving(GetEllen(), true);
		GetEllen()->MoveIgnoreActorAdd(GetRuiz());
		GetRuiz()->WalkTo(Plan(5.75, -0.85), RuizWalk);
	});
	Wait(1.5f);
	Line(SaysRuiz, LOCTEXT("3.01", "Sheriff's department! Ms. Pruitt? You can come out now!"));
	Until([this] { return GetRuiz()->HasArrived(); }, 14.f);
	const TSharedRef<bool> bIn = MakeShared<bool>(false);
	Aim(LOCTEXT("O.LetIn", "Let the deputy in"));
	Do([this, bIn]
	{
		GetRuiz()->Face(GetEllen());
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("LetIn", "Unlock the door"), [this, bIn]
		{
			*bIn = true;
			Sound(TEXT("Keys"), Plan(5.4, 0.1, 1.0), 0.6f);
			Sound(TEXT("Lock"), Plan(5.4, 0.1, 1.0), 0.9f);
			Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
			Door(TEXT("Door_Front"))->SetOpen(true);
		});
		Meanwhile([this, bIn, Next = 0.4f](float Delta) mutable
		{
			Next -= Delta;
			if (Next <= 0.f && !*bIn && !Door(TEXT("Door_Front"))->IsOpen())
			{
				Next = 14.f;
				Sound(TEXT("Knock_Slow"), Plan(5.75, -0.1, 1.3), 1.f, 2600.f);
			}
			return *bIn;
		});
	});
	// Or she is out in the yard already.
	Until([this, bIn, HowFar] { return *bIn || (HowFar() < 270.0 && (Door(TEXT("Door_Front"))->IsOpen() || GetEllen()->GetActorLocation().X < 0.0)); });
	Do([this, bIn]
	{
		*bIn = true;
		GetHUD()->SetObjective(FText::GetEmpty());
		Item(TEXT("KeyOnHook"))->SetShown(false);
		Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
		Door(TEXT("Door_Front"))->SetRefusal(false, FText::GetEmpty());
		Door(TEXT("Door_Front"))->SetOpen(true);
		GetRuiz()->Face(GetEllen());
	});
	Wait(0.9f);
	Line(SaysRuiz, LOCTEXT("3.02", "Ellen Pruitt? I'm Deputy Ruiz. Are you hurt?"));
	Line(SaysEllen, LOCTEXT("3.03", "No. No, I'm okay."));
	Line(SaysRuiz, LOCTEXT("3.04", "Is he still in there?"));
	Line(SaysEllen, LOCTEXT("3.05", "I don't know. I never heard him leave."));
	Line(SaysRuiz, LOCTEXT("3.06", "All right. Stay behind me, and don't touch anything."));

	// He goes first, through every room.
	Aim(LOCTEXT("O.Stay", "Stay with Deputy Ruiz"));
	GoTo(5.75, 1.75, Plan(5.75, 6.0, 1.5));
	Do([this]
	{
		if (Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn())
		{
			return;
		}
		Do([this] { GetRuiz()->Face(GetEllen()); });
		Line(SaysRuiz, LOCTEXT("3.07", "Where's the light switch for this hall?"));
		Line(SaysEllen, LOCTEXT("3.08", "Behind the bedroom door. Don't ask."));
	});
	GoTo(6.98, 2.25, Plan(6.55, 1.92, 1.15), 0.f);
	Do([this]
	{
		if (!Find<ALampActor>(TEXT("HallLight"))->IsSwitchedOn())
		{
			Sound(TEXT("Switch"), Plan(6.57, 1.92, 1.15), 0.8f);
			SetLamp(TEXT("HallLight"), true);
		}
	});
	GoTo(10.55, 2.85, Plan(11.15, 3.75, 1.3));
	Do([this] { Door(TEXT("Door_Closet"))->SetOpen(true); });
	Wait(1.3f);
	Line(SaysRuiz, LOCTEXT("3.11", "Closet's clear."));
	GoTo(4.25, 7.25, Plan(3.6, 9.0, 1.4));
	Do([this]
	{
		if (!Find<ALampActor>(TEXT("KitchenLight"))->IsSwitchedOn())
		{
			Sound(TEXT("Switch"), Plan(4.93, 7.40, 1.15), 0.8f);
			SetLamp(TEXT("KitchenLight"), true);
		}
	});
	Wait(0.6f);
	Line(SaysRuiz, LOCTEXT("3.10", "There's your window."));
	Wait(0.6f);
	GoTo(7.35, 5.4, Plan(10.5, 5.4, 1.2), 4.f);
	Wait(0.6f);
	GoTo(7.45, 7.1, Plan(10.6, 8.2, 0.9), 4.f);
	Wait(0.6f);
	// He stands right on it.
	GoTo(5.95, 7.86, Plan(5.39, 8.63, 0.9));
	Do([this] { Sound(TEXT("Hollow"), Plan(6.0, 7.9), 1.1f, 1500.f); });
	Wait(1.2f);
	Line(SaysRuiz, LOCTEXT("3.12", "Just the washer."));
	GoTo(5.75, 4.55, Plan(5.75, 0.0, 1.6), 0.f);
	Do([this] { GetRuiz()->Face(GetEllen()); });
	Until([HowFar] { return HowFar() < 380.0; }, 30.f);
	Aim(FText::GetEmpty());
	Line(SaysRuiz, LOCTEXT("3.20", "Kitchen window's broken, and there's nobody here. Looks like he saw himself out."));
	Line(SaysEllen, LOCTEXT("3.21", "Did he take anything?"));
	Line(SaysRuiz, LOCTEXT("3.22", "You'd know better than me. Boxes, mostly. They hear a place is empty, and they come for the copper."));
	Line(SaysRuiz, LOCTEXT("3.25", "I can run you to the motel. Or I come by again in an hour."));
	Ask(LOCTEXT("3.30", "I'll go to the motel."), LOCTEXT("3.40", "I'll be okay here."), [this](bool bMotel) { Game->Facts.bWantedMotel = bMotel; });
	Do([this, HowFar]
	{
		if (Game->Facts.bWantedMotel)
		{
			Line(SaysEllen, LOCTEXT("3.30", "I'll go to the motel."));
			Line(SaysRuiz, LOCTEXT("3.31", "Good. Get your things. I'll wait right here."));
			Chore(LOCTEXT("O.Bag", "Get your suitcase from the end bedroom"), TEXT("Suitcases"), LOCTEXT("TakeBag", "Take your things"), [this] { Sound(TEXT("Bag"), GetEllen()->GetActorLocation(), 0.8f); });
			Aim(LOCTEXT("O.Back", "Go back to Deputy Ruiz"));
			Until([HowFar] { return HowFar() < 420.0; });
			Aim(FText::GetEmpty());
			Do([this] { Sound(TEXT("Police_Radio"), GetRuiz()->GetActorLocation(), 0.5f, 900.f); });
			Wait(0.8f);
			Line(LOCTEXT("Radio", "RADIO"), LOCTEXT("3.32", "Unit four, tree down across Route 9, with a car under it. You're the closest."));
			Line(SaysRuiz, LOCTEXT("3.33", "I have to take that. Ten minutes, Ms. Pruitt. Lock the door behind me, and I'll come straight back for you."));
		}
		else
		{
			Line(SaysEllen, LOCTEXT("3.40", "I'll be okay here."));
			Line(SaysRuiz, LOCTEXT("3.41", "All right. Lock the door behind me. I'll be back in an hour."));
		}
	});
	Do([this]
	{
		Door(TEXT("Door_Front"))->SetOpen(true);
		Night->GetRescue()->SendAway();
	});
	Until([this] { return Night->GetRescue()->IsHeOutOfTheHouse(); }, 25.f);
	LockUp();
	Aim(FText::GetEmpty());
	Until([this] { return Night->GetRescue()->IsGone(); }, 25.f);
	Wait(1.5f);
	Think(LOCTEXT("3.50", "It's over. There's nobody here."));
	Wait(2.5f);
}

// Beat 4: the glass

void AStoryDirector::PlayGlass()
{
	Do([this]
	{
		Door(TEXT("Door_Front"))->SetStoryUse(LOCTEXT("Locked", "Locked"), [this] { Sound(TEXT("Door_Rattle"), Plan(5.75, 0.1, 1.0), 0.4f); });
		if (Beat == EStoryBeat::Glass)
		{
			// Picked up from a saved game.
			LookThroughHer();
			PutEllen(5.75f, 1.7f, 0.f);
			GetHUD()->SetBlack(1.f);
			GetHUD()->FadeBlack(0.f, 1.5f);
		}
		GetHUD()->ShowStamp(LOCTEXT("S.Glass", "SAT OCT 15 2011\n3:25 AM"));
	});
	Reach(EStoryBeat::Glass);
	Wait(1.2f);
	Think(LOCTEXT("4.01", "Well, I'm not going back to sleep. I can sweep up the glass."));
	const FText Goal = LOCTEXT("O.Sweep", "Sweep up the glass in the kitchen");
	Chore(Goal, TEXT("Broom"), LOCTEXT("TakeBroom", "Take the broom"), [this]
	{
		PickUp(Item(TEXT("Broom")), FVector(60.f, 25.f, -106.f), FRotator(0.f, 90.f, 7.f));
		Sound(TEXT("Broom"), GetEllen()->GetActorLocation(), 0.4f);
	});
	Aim(Goal);
	Until([this] { return IsLookingAt(Plan(3.6, 7.9), 34.f, 420.f); }, 6.f);
	Wait(1.4f);
	Think(LOCTEXT("4.02", "Where's the glass?"));
	const TSharedRef<bool> bOut = MakeShared<bool>(false);
	Do([this, bOut]
	{
		Item(TEXT("WindowPlace"))->SetUse(LOCTEXT("LeanOut", "Lean out of the window"), [this, bOut] { *bOut = true; Item(TEXT("WindowPlace"))->ClearUse(); });
		Meanwhile([this, bOut, Seconds = 0.f](float Delta) mutable
		{
			Seconds += Delta;
			if (Seconds > 9.f && !*bOut)
			{
				GetHUD()->SetObjective(LOCTEXT("O.LookOut", "Look out of the broken window"));
				return true;
			}
			return *bOut;
		});
	});
	Until([bOut] { return *bOut; });
	Do([this]
	{
		PutDown(Plan(4.42, 8.18), FRotator(0.f, 90.f, 0.f));
		GetHUD()->SetTapeOnly(true);
		FreezeEllen(true);
		const ACameraActor* From = Find<ACameraActor>(TEXT("GlassCamera"));
		Beam = GetWorld()->SpawnActor<ASpotLight>(From->GetActorLocation() + FVector(4.0, 16.0, -8.0), FRotator::ZeroRotator);
		USpotLightComponent* Light = CastChecked<USpotLightComponent>(Beam->GetLightComponent());
		Light->SetMobility(EComponentMobility::Movable);
		// A new one points at the floor, and adds that to whatever it is given.
		Beam->SetActorRotation(From->GetActorRotation());
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(26.f);
		Light->SetInnerConeAngle(22.f);
		Light->SetOuterConeAngle(30.f);
		Light->SetAttenuationRadius(900.f);
		Light->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f));
		LookThrough(TEXT("GlassCamera"), 1.1f);
	});
	Wait(2.2f);
	Think(LOCTEXT("4.03", "The glass is outside."));
	Wait(1.6f);
	Think(LOCTEXT("4.04", "...All the glass is on the outside."));
	Wait(1.f);
	Do([this]
	{
		LookThroughHer(0.8f);
		GetWorld()->GetFirstPlayerController()->SetControlRotation(FRotator(-4.f, 0.f, 0.f));
		Beam->Destroy();
		Beam = nullptr;
		GetHUD()->SetTapeOnly(false);
		GetHUD()->SetObjective(FText::GetEmpty());
		FreezeEllen(false);
	});
	Wait(0.7f);
}

// Beat 5: the hunt

void AStoryDirector::PlayHunt()
{
	Do([this]
	{
		if (Beat == EStoryBeat::Hunt)
		{
			LookThroughHer();
			PutEllen(3.6f, 7.85f, 0.f);
			GetHUD()->SetBlack(1.f);
			GetHUD()->FadeBlack(0.f, 0.8f);
			GetHUD()->ShowStamp(LOCTEXT("S.Hunt", "SAT OCT 15 2011\n3:27 AM"));
		}
	});
	Reach(EStoryBeat::Hunt);
	Do([this]
	{
		Item(TEXT("KeyOnHook"))->SetShown(false);
		Door(TEXT("Door_Front"))->SetStoryUse(FText::GetEmpty(), nullptr);
		Door(TEXT("Door_Front"))->SetRefusal(true, LOCTEXT("5.30", "The key. It was on the hook."));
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
			Thought(LOCTEXT("5.32", "The key. He had the key."));
		});
		const auto Notice = [this](const FText& Text, TFunction<bool(float)> Notices)
		{
			Meanwhile([this, Text, Notices](float Delta)
			{
				if (Night->GetPhase() != ENightPhase::Hunt)
				{
					return true;
				}
				if (!Notices(Delta) || !GetHUD()->GetThought().IsEmpty())
				{
					return false;
				}
				Thought(Text);
				return true;
			});
		};
		Notice(LOCTEXT("5.31", "There's a bed down there."), [this, Stared = 0.f](float Delta) mutable
		{
			Stared = GetEllen()->IsFlashlightOn() && IsLookingAt(Item(TEXT("HatchOpen"))->GetActorLocation() + FVector(0, 0, 4), 22.f, 260.f) ? Stared + Delta : 0.f;
			return Stared > 0.5f;
		});
		// The windows, for anyone who thinks of them.
		Notice(LOCTEXT("5.35", "Screwed shut. Every single one."), [this, Stared = 0.f](float Delta) mutable
		{
			const bool bWindow = IsLookingAt(Plan(2.5, 0.0, 1.5), 14.f, 200.f) || IsLookingAt(Plan(9.25, 0.0, 1.5), 14.f, 200.f) || IsLookingAt(Plan(9.25, 9.0, 1.5), 14.f, 200.f);
			Stared = bWindow ? Stared + Delta : 0.f;
			return Stared > 1.1f;
		});
		// Down at the end of the drive, somebody can see her.
		Notice(LOCTEXT("5.33", "Headlights. That's him. That's Ruiz."), [this](float)
		{
			const FVector Here = GetEllen()->GetActorLocation();
			if (Here.X > -2050.0 || FMath::Abs(Here.Y - 575.0) > 700.0)
			{
				return false;
			}
			Night->HurryHelp(16.f);
			return true;
		});
		// The one thing he says: through the bathroom door, or somewhere in the dark if she never locks herself in.
		Meanwhile([this](float)
		{
			AVisitorCharacter* He = Night->GetVisitor();
			if (Night->GetPhase() != ENightPhase::Hunt || !He)
			{
				return true;
			}
			const ADoorActor* Locked = He->GetLockedDoor();
			const double Away = FVector::Dist(He->GetActorLocation(), GetEllen()->GetActorLocation());
			const bool bAtDoor = Locked && Locked->IsInside(GetEllen()->GetActorLocation()) && He->GetStateSeconds() > 0.7f;
			const bool bInTheDark = Night->GetHuntTime() > 105.f && He->GetState() == EVisitorState::Searching && Away > 330.0 && Away < 900.0;
			if ((!bAtDoor && !bInTheDark) || GetHUD()->IsSpeaking())
			{
				return false;
			}
			bHeSpoke = true;
			AChapterHUD::ShowLine(GetEllen(), SaysMan, LOCTEXT("5.20", "They already looked."), 0.f, He);
			return true;
		});
	});
	Wait(1.f);
	Think(LOCTEXT("5.01", "He never left."));
	// She calls as soon as he is far enough away not to hear it.
	Until([this]
	{
		const AVisitorCharacter* He = Night->GetVisitor();
		return Night->GetHuntTime() > 30.f || (Night->GetHuntTime() > 7.f && He && FVector::Dist(He->GetActorLocation(), GetEllen()->GetActorLocation()) > 620.0);
	});
	Do([this] { GetEllen()->GetPhone()->Call = LOCTEXT("Calling", "Calling 911"); Sound2D(TEXT("Phone_Dial"), 0.3f); });
	Wait(2.f);
	Line(SaysEllen, LOCTEXT("5.10", "It's me again. He's still here. He's in the house."));
	Line(SaysDispatcher, LOCTEXT("5.11", "Deputy Ruiz is turning around. Nine minutes. Get behind a door that locks."));
	Do([this]
	{
		GetEllen()->GetPhone()->Call = FText::GetEmpty();
		Night->HurryHelp(170.f);
	});
	const auto At = [this](float Seconds, const FText& Text)
	{
		Until([this, Seconds] { return Night->GetHuntTime() >= Seconds; });
		Do([this, Text]
		{
			if (Night->GetPhase() == ENightPhase::Hunt)
			{
				GetEllen()->GetPhone()->Receive(FromDanny, Text);
			}
		});
	};
	At(52.f, LOCTEXT("M.Heard", "The county called me. Are you ok??"));
	At(104.f, LOCTEXT("M.PickUp", "Ellen pick up"));
	Until([] { return false; });
}

// The endings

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

void AStoryDirector::PlaySurvived()
{
	Later(LOCTEXT("S.After", "SAT OCT 15 2011\n8:20 AM"), [this]
	{
		Night->GetSuspense()->SetMood(EMood::Quiet);
		for (TActorIterator<ADeputyCharacter> It(GetWorld()); It; ++It)
		{
			It->Destroy();
		}
		MakeItDay();
		SetLamp(TEXT("HallLight"), true);
		GetEllen()->SetFlashlight(false);
		GetEllen()->UnCrouch();
		LookThroughHer();
		PutEllen(5.84f, 6.45f, -8.f);
		GetWorld()->GetFirstPlayerController()->SetControlRotation(FRotator(-13.f, -7.f, 0.f));
		ShineDay(5.10f, 6.62f, 1.75f, 5.f);
		GetWorld()->GetFirstPlayerController()->SetIgnoreMoveInput(true);
		GetHUD()->SetTapeOnly(true);
		Item(TEXT("KeyByHatch"))->SetShown(false);
		Door(TEXT("Door_Utility"))->SetOpen(true);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Officer = GetWorld()->SpawnActor<ADeputyCharacter>(Plan(5.36, 7.78, 0.92), FRotator(0.f, 150.f, 0.f), Params);
		Officer->SetFlashlight(false);
		Officer->Face(GetEllen());
	}, 2.2f);
	Wait(1.f);
	Line(SaysRuiz, LOCTEXT("7.01", "There's a bed down there. Oldest newspaper's from 2009."));
	Wait(0.7f);
	Line(SaysEllen, LOCTEXT("7.02", "Dad was still living here in 2009."));
	Wait(2.4f);
	Line(SaysEllen, LOCTEXT("7.03", "Why did he break the window?"));
	Wait(1.2f);
	Line(SaysRuiz, LOCTEXT("7.04", "So you'd call us."));
	Wait(1.f);
	Line(SaysRuiz, LOCTEXT("7.05", "So we'd come, and tell you there was nobody here."));
	Wait(2.2f);
	Do([this] { GetHUD()->FadeBlack(1.f, 0.4f); FreezeEllen(true); });
	Wait(2.f);
	ShowEndMenu([this]
	{
		return FText::Format(LOCTEXT("EndSurvived", "You made it through the night. Five small things were wrong that evening. You saw {0} of them."), FMath::Min(Game->Facts.Signs.Num(), 5));
	});
}

void AStoryDirector::PlayCaught()
{
	Do([this]
	{
		FreezeEllen(true);
		GetHUD()->CancelAsk();
		GetEllen()->GetPhone()->Call = FText::GetEmpty();
		GetHUD()->SetObjective(FText::GetEmpty());
		GetHUD()->FadeBlack(1.f, 0.12f);
		Night->GetSuspense()->SetMood(EMood::Quiet);
		GetHUD()->SetTapeOnly(true);
	});
	Wait(1.4f);
	Do([this]
	{
		// The first time, nobody has looked yet.
		if (!bHeSpoke && Beat == EStoryBeat::Hunt)
		{
			Line(SaysMan, LOCTEXT("5.20", "They already looked."));
			Wait(1.2f);
		}
	});
	Do([this]
	{
		if (Game->bSawCaughtEnding)
		{
			return;
		}
		Game->bSawCaughtEnding = true;
		Later(LOCTEXT("S.Morning", "SAT OCT 15 2011\n9:20 AM"), [this]
		{
			// Everything is where it belongs, except for her and Dad's car.
			MakeItDay();
			for (const TCHAR* Name : {TEXT("LivingLamp"), TEXT("DadsLamp"), TEXT("EllenLamp"), TEXT("HallLight"), TEXT("KitchenLight"), TEXT("BathroomLight"), TEXT("PorchLight")})
			{
				SetLamp(Name, false);
			}
			for (const TCHAR* Name : {TEXT("Door_Ellen"), TEXT("Door_Utility"), TEXT("Door_Dad"), TEXT("Door_Bathroom")})
			{
				Door(Name)->SetLocked(false);
				Door(Name)->SetOpen(true);
			}
			Door(TEXT("Door_Front"))->SetOpen(false);
			Item(TEXT("HatchOpen"))->SetShown(false);
			Item(TEXT("HatchRug"))->SetShown(true);
			Item(TEXT("KeyByHatch"))->SetShown(false);
			Item(TEXT("KeyOnHook"))->SetShown(true);
			GetEllen()->SetActorHiddenInGame(true);
			Find<AActor>(TEXT("DadsCar"))->SetActorHiddenInGame(true);
			APoliceCarActor* Car = GetWorld()->SpawnActor<APoliceCarActor>(Plan(5.75, -8.2, -0.4), FRotator(0.f, -90.f, 0.f));
			Car->ComeQuietly();
			LookThrough(TEXT("MorningDrive"));
		}, 2.f);
		Wait(1.f);
		Do([this] { Sound2D(TEXT("Police_Radio"), 0.25f); });
		Do([this]
		{
			Meanwhile([this, Shot = 0, Seconds = 0.f](float Delta) mutable
			{
				Seconds += Delta * PaceVariable.GetValueOnGameThread();
				if (Seconds > 2.4f + 2.f * Shot)
				{
					Shot == 0 ? ShineDay(9.25f, 7.9f, 1.9f, 9.f) : ShineDay(6.1f, 1.3f, 1.9f, 5.f);
					LookThrough(Shot++ == 0 ? TEXT("MorningBed") : TEXT("MorningHook"));
				}
				return Shot > 1;
			});
		});
		Line(SaysRuiz, LOCTEXT("8.01", "418 Larch Road. The movers called it in. House is empty, bed's made, car's gone."));
		Wait(0.9f);
		Do([this] { ShineDay(5.75f, 6.9f, 2.1f, 7.f); LookThrough(TEXT("MorningRug")); });
		Wait(1.1f);
		Line(SaysRuiz, LOCTEXT("8.02", "Looks like she saw herself out."));
		Wait(2.6f);
		Do([this] { GetHUD()->FadeBlack(1.f, 0.3f); });
		Wait(1.4f);
	});
	ShowEndMenu([]
	{
		// One thing worth knowing each time, so the next night goes better.
		static int32 Turn = 0;
		const FText Tips[] = {
			LOCTEXT("Tip1", "He sees a flashlight from far away. Turn it off when you hear him."),
			LOCTEXT("Tip2", "Silence your phone before somebody calls. Hold V."),
			LOCTEXT("Tip3", "He hears doors and footsteps. Crouch to move quietly."),
			LOCTEXT("Tip4", "The bathroom door locks from the inside. When he means it, it won't hold him for long."),
			LOCTEXT("Tip5", "The radio in the end bedroom works in the dark, and he can't leave it alone."),
			LOCTEXT("Tip6", "The front door key lies where he comes out. At the end of the drive, help is closer.")};
		return Tips[Turn++ % UE_ARRAY_COUNT(Tips)];
	});
}

#undef LOCTEXT_NAMESPACE
