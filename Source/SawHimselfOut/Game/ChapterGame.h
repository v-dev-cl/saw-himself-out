#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/SaveGame.h"
#include "ChapterGame.generated.h"

/** What the level does when it opens. */
UENUM(BlueprintType)
enum class EChapterStart : uint8
{
	Title,
	Story,
	Tutorial,
	/** The house and one night without any story. For tests and for taking pictures. */
	FreeRoam
};

/** The parts of the story, in order. A saved game starts at one of these. */
UENUM(BlueprintType)
enum class EStoryBeat : uint8
{
	/** An ordinary evening, packing. */
	Evening,
	/** 2:47 in the morning. */
	Window,
	/** Deputy Ruiz looks through the house. */
	Deputy,
	/** She wants to sweep up. */
	Glass,
	Hunt
};

/** What the player has said and seen so far. The endings depend on it. */
USTRUCT()
struct FStoryFacts
{
	GENERATED_BODY()

	/** She called 911 herself, instead of writing to her brother. */
	UPROPERTY()
	bool bCalled911 = true;

	/** She wanted a ride to the motel. */
	UPROPERTY()
	bool bWantedMotel = false;

	/** Which of the five small things she looked at. */
	UPROPERTY()
	TSet<FName> Signs;
};

/** Options and the last safe point, kept between runs. */
UCLASS()
class SAWHIMSELFOUT_API UChapterSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	float Volume = 0.8f;

	UPROPERTY()
	float Music = 0.8f;

	UPROPERTY()
	float MouseSpeed = 1.f;

	UPROPERTY()
	bool bInvertMouse = false;

	/** Added to the exposure, in stops. */
	UPROPERTY()
	float Brightness = 0.f;

	UPROPERTY()
	bool bTapeEffect = true;

	UPROPERTY()
	bool bHasCheckpoint = false;

	UPROPERTY()
	EStoryBeat Checkpoint = EStoryBeat::Evening;

	UPROPERTY()
	FStoryFacts Facts;

	/** Which story this was saved in. The first one had other parts, so its checkpoints mean nothing now. */
	UPROPERTY()
	int32 Story = 0;
};

/** Lives as long as the game runs, so it carries choices from one opening of the level to the next. */
UCLASS()
class SAWHIMSELFOUT_API UChapterGame : public UGameInstance
{
	GENERATED_BODY()

public:
	static UChapterGame* Get(const UObject* WorldContext);

	virtual void Init() override;

	/** Opens the level again to do this next. */
	void Begin(EChapterStart What, EStoryBeat From = EStoryBeat::Evening);

	/** What the level that is open now should do. The console variable sho.Start wins. */
	EChapterStart GetStart() const;
	EStoryBeat GetBeat() const;

	UChapterSave* GetSave() const { return Save; }

	/** Remembers how far she got. */
	void ReachCheckpoint(EStoryBeat Reached);

	/** Puts the options into effect in this world. */
	void ApplyOptions() const;
	void SaveOptions() const;

	FStoryFacts Facts;

	/** The long version of being caught is only worth seeing once. */
	bool bSawCaughtEnding = false;

private:
	/** Tests leave the player's own saved game alone. */
	bool IsTest() const;

	UPROPERTY()
	TObjectPtr<UChapterSave> Save;

	EChapterStart Start = EChapterStart::Title;
	EStoryBeat Beat = EStoryBeat::Evening;
};
