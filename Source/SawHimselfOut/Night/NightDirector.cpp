#include "Night/NightDirector.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Night/RescueScene.h"
#include "Night/SuspenseComponent.h"
#include "Night/VisitorCharacter.h"
#include "Sound/SoundBase.h"
#include "UI/ChapterHUD.h"
#include "World/HouseSubsystem.h"
#include "World/StoryItem.h"

#define LOCTEXT_NAMESPACE "Night"

ANightDirector::ANightDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Suspense = CreateDefaultSubobject<USuspenseComponent>(TEXT("Suspense"));
}

void ANightDirector::BeginPlay()
{
	Super::BeginPlay();
	EnterPhase(ENightPhase::Evening);
}

AChapterHUD* ANightDirector::GetHUD() const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	return Player ? Cast<AChapterHUD>(Player->GetHUD()) : nullptr;
}

void ANightDirector::Say(const FText& Text, float Seconds) const
{
	AChapterHUD::ShowThought(UGameplayStatics::GetPlayerPawn(this, 0), Text, Seconds);
}

void ANightDirector::LetStoryDecide()
{
	bStoryDecides = true;
}

void ANightDirector::HurryHelp(float Seconds)
{
	HuntSeconds = FMath::Min(HuntSeconds, PhaseSeconds + Seconds);
}

void ANightDirector::CutPower()
{
	if (Phase == ENightPhase::Evening)
	{
		EnterPhase(ENightPhase::PowerCut);
	}
}

void ANightDirector::EnterPhase(ENightPhase NewPhase)
{
	Phase = NewPhase;
	PhaseSeconds = 0.f;
	LinesSaid = 0;
	UHouseSubsystem* House = UHouseSubsystem::Get(this);

	switch (Phase)
	{
	case ENightPhase::Evening:
		House->SetPower(true);
		break;

	case ENightPhase::PowerCut:
		House->SetPower(false);
		UGameplayStatics::PlaySound2D(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Power_Down.Power_Down")), 0.8f);
		break;

	case ENightPhase::Hunt:
		for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
		{
			if (It->ActorHasTag(TEXT("Hatch")))
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				Visitor = GetWorld()->SpawnActor<AVisitorCharacter>(It->GetActorLocation() + FVector(0.f, 0.f, 92.f), It->GetActorRotation(), Params);
				break;
			}
		}
		if (Visitor)
		{
			Visitor->OnCaught.AddUObject(this, &ANightDirector::OnCaught);
			Visitor->BeginHunt();
		}
		Suspense->SetVisitor(Visitor);
		Suspense->SetMood(EMood::Hunt);
		break;

	case ENightPhase::Rescue:
		if (Visitor)
		{
			Visitor->Leave();
		}
		Suspense->SetMood(EMood::Rescue);
		Rescue = GetWorld()->SpawnActor<ARescueScene>();
		if (AChapterHUD* HUD = GetHUD())
		{
			HUD->SetObjective(LOCTEXT("ObjectiveRescue", "Go to the deputies, or wait for them to find you"));
		}
		break;

	case ENightPhase::Survived:
		if (Visitor)
		{
			Visitor->Destroy();
		}
		if (bStoryDecides)
		{
			break;
		}
		FinishWith(LOCTEXT("Survived", "You made it."), LOCTEXT("SurvivedLine", "They searched all night. He was already gone."));
		break;

	case ENightPhase::Caught:
	{
		if (bStoryDecides)
		{
			break;
		}
		// One thing worth knowing each time, so the next night goes better.
		static int32 Turn = 0;
		const FText Tips[] = {
			LOCTEXT("Tip1", "He sees a flashlight from far away. Turn it off when you hear him."),
			LOCTEXT("Tip2", "He hears doors and footsteps. Crouch to move quietly."),
			LOCTEXT("Tip3", "The bathroom door locks from the inside, but it only holds him once."),
			LOCTEXT("Tip4", "The radio still works in the dark, and he can't leave it alone."),
			LOCTEXT("Tip5", "Listen for his boots. When they stop, he is looking around.")};
		FinishWith(LOCTEXT("Caught", "\"There you are.\""), Tips[Turn++ % UE_ARRAY_COUNT(Tips)]);
		break;
	}
	}
}

void ANightDirector::OnCaught()
{
	if (Phase == ENightPhase::Hunt)
	{
		EnterPhase(ENightPhase::Caught);
	}
}

void ANightDirector::FinishWith(const FText& Title, const FText& Line)
{
	Suspense->SetMood(EMood::Quiet);
	if (AChapterHUD* HUD = GetHUD())
	{
		HUD->SetTitle(Title, Line);
	}
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		const float FadeSeconds = Phase == ENightPhase::Caught ? 0.15f : 1.5f;
		Player->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, /*bShouldFadeAudio=*/false, /*bHoldWhenFinished=*/true);
		if (APawn* Pawn = Player->GetPawn())
		{
			Pawn->DisableInput(Player);
		}
	}
}

void ANightDirector::KeepInYard()
{
	APawn* Ellen = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Ellen || !Yard.bIsValid)
	{
		return;
	}
	const FVector Here = Ellen->GetActorLocation();
	const FVector2D Inside = Yard.GetClosestPointTo(FVector2D(Here));
	if (Inside.Equals(FVector2D(Here), 0.1))
	{
		return;
	}
	Ellen->SetActorLocation(FVector(Inside, Here.Z));
	if (GetWorld()->GetTimeSeconds() > NextYardLine)
	{
		NextYardLine = GetWorld()->GetTimeSeconds() + 9.0;
		Say(LOCTEXT("Yard", "Nothing out there but trees. Miles of them."));
	}
}

void ANightDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PhaseSeconds += DeltaSeconds;
	KeepInYard();

	const auto SayAfter = [this](int32 Index, float Seconds, const FText& Text)
	{
		if (LinesSaid == Index && PhaseSeconds >= Seconds)
		{
			++LinesSaid;
			Say(Text);
		}
	};
	UHouseSubsystem* House = UHouseSubsystem::Get(this);

	switch (Phase)
	{
	case ENightPhase::Evening:
	{
		if (bStoryDecides)
		{
			break;
		}
		SayAfter(0, 1.5f, LOCTEXT("Evening", "Last night in the place. Then it's just a house."));
		// The lights stutter shortly before they fail.
		const float Left = EveningSeconds - PhaseSeconds;
		House->SetPower(!((Left < 7.f && Left > 6.85f) || (Left < 6.6f && Left > 6.5f) || (Left < 2.f && Left > 1.75f)));
		if (Left <= 0.f)
		{
			EnterPhase(ENightPhase::PowerCut);
		}
		break;
	}

	case ENightPhase::PowerCut:
		SayAfter(0, 1.5f, LOCTEXT("PowerOut", "Everything just died. The power's out."));
		if (LinesSaid == 1 && PhaseSeconds > HeadStartSeconds - 3.f)
		{
			++LinesSaid;
			for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(TEXT("Hatch")))
				{
					House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Hatch.Hatch")), It->GetActorLocation(), 1.f, 2600.f);
				}
			}
			// The rug is thrown back, and the hatch stands open.
			for (TActorIterator<AStoryItem> It(GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(TEXT("HatchRug")) || It->ActorHasTag(TEXT("HatchOpen")))
				{
					It->SetShown(It->ActorHasTag(TEXT("HatchOpen")));
				}
			}
		}
		SayAfter(2, HeadStartSeconds - 0.8f, LOCTEXT("Hatch", "That came from under the house."));
		if (PhaseSeconds >= HeadStartSeconds)
		{
			EnterPhase(ENightPhase::Hunt);
		}
		break;

	case ENightPhase::Hunt:
	{
		SayAfter(0, 1.f, LOCTEXT("HideNow", "The bathroom locks. Or somewhere dark. Just be quiet."));
		SayAfter(1, 7.f, LOCTEXT("OnTheirWay", "The police are on their way. I only have to last until they get here."));
		const float TimeLeft = HuntSeconds - PhaseSeconds;
		if (LinesSaid < 3 && TimeLeft < 14.5f)
		{
			LinesSaid = 3;
			UGameplayStatics::PlaySound2D(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Siren.Siren")), 0.45f);
			Say(LOCTEXT("Siren", "A siren. Oh, thank God. Just a little longer."));
		}
		if (AChapterHUD* HUD = GetHUD())
		{
			const int32 Left = FMath::Max(0, FMath::CeilToInt(TimeLeft));
			HUD->SetObjective(FText::Format(LOCTEXT("Objective", "Stay hidden until the police arrive   {0}"), FText::FromString(FString::Printf(TEXT("%d:%02d"), Left / 60, Left % 60))));
		}
		if (PhaseSeconds >= HuntSeconds)
		{
			EnterPhase(ENightPhase::Rescue);
		}
		break;
	}

	case ENightPhase::Rescue:
		if (Rescue && Rescue->HasFoundHer())
		{
			if (AChapterHUD* HUD = GetHUD())
			{
				HUD->SetObjective(FText::GetEmpty());
			}
		}
		if (Rescue && Rescue->IsOver())
		{
			EnterPhase(ENightPhase::Survived);
		}
		break;

	case ENightPhase::Survived:
	case ENightPhase::Caught:
		if (!bStoryDecides && PhaseSeconds > 6.f)
		{
			PhaseSeconds = -100.f;
			UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
		}
		break;
	}
}

#undef LOCTEXT_NAMESPACE
