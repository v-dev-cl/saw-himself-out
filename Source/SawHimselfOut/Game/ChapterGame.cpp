#include "Game/ChapterGame.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SaveName = TEXT("Chapter");

	constexpr int32 ThisStory = 2;
	constexpr int32 LastBeat = static_cast<int32>(EStoryBeat::Hunt);

	/** The same as in Tools/build_house.py. */
	constexpr float UsualExposure = 1.35f;

	TAutoConsoleVariable<int32> StartVariable(TEXT("sho.Start"), -1,
		TEXT("What the level does when it opens: 0 title, 1 story, 2 tutorial, 3 free roam. -1 leaves it to the menus."));
	TAutoConsoleVariable<int32> BeatVariable(TEXT("sho.Beat"), -1,
		TEXT("The part of the story to start from, 0 to 4. -1 leaves it to the menus."));
}

UChapterGame* UChapterGame::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return World ? World->GetGameInstance<UChapterGame>() : nullptr;
}

bool UChapterGame::IsTest() const
{
	return StartVariable.GetValueOnGameThread() >= 0;
}

void UChapterGame::Init()
{
	Super::Init();
	Save = IsTest() ? nullptr : Cast<UChapterSave>(UGameplayStatics::LoadGameFromSlot(SaveName, 0));
	if (!Save)
	{
		Save = NewObject<UChapterSave>(this);
	}
	if (Save->Story != ThisStory)
	{
		// The options stay.
		Save->Story = ThisStory;
		Save->bHasCheckpoint = false;
		Save->Checkpoint = EStoryBeat::Evening;
		Save->Facts = FStoryFacts();
	}
}

EStoryBeat UChapterGame::GetBeat() const
{
	const int32 Forced = BeatVariable.GetValueOnGameThread();
	return Forced >= 0 ? static_cast<EStoryBeat>(FMath::Min(Forced, LastBeat)) : Beat;
}

EChapterStart UChapterGame::GetStart() const
{
	const int32 Forced = StartVariable.GetValueOnGameThread();
	return Forced >= 0 ? static_cast<EChapterStart>(FMath::Min(Forced, 3)) : Start;
}

void UChapterGame::Begin(EChapterStart What, EStoryBeat From)
{
	Start = What;
	Beat = From;
	if (IsTest())
	{
		// Menus still work in a test. They just steer the variable instead.
		StartVariable->Set(static_cast<int32>(What), ECVF_SetByConsole);
	}
	if (What == EChapterStart::Story && From == EStoryBeat::Evening)
	{
		Facts = FStoryFacts();
	}
	UGameplayStatics::SetGamePaused(this, false);
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void UChapterGame::ReachCheckpoint(EStoryBeat Reached)
{
	Beat = Reached;
	Save->bHasCheckpoint = true;
	Save->Checkpoint = Reached;
	Save->Facts = Facts;
	SaveOptions();
}

void UChapterGame::SaveOptions() const
{
	if (!IsTest())
	{
		UGameplayStatics::SaveGameToSlot(Save, SaveName, 0);
	}
}

void UChapterGame::ApplyOptions() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (FAudioDeviceHandle Audio = World->GetAudioDevice())
	{
		Audio->SetTransientPrimaryVolume(Save->Volume);
	}
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		It->Settings.AutoExposureBias = UsualExposure + Save->Brightness;
	}
}
