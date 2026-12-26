#pragma once

#include "CoreMinimal.h"
#include "Game/ChapterGame.h"
#include "GameFramework/Actor.h"
#include "Night/NightDirector.h"
#include "StoryDirector.generated.h"

class ADoorActor;
class AEllenCharacter;
class AChapterHUD;
class ALampActor;
class APointLight;
class UAudioComponent;
class AStoryItem;
class AVisitorCharacter;

/** Plays the chapter in design/script.md from the first tape to the last message, and the title screen and tutorial.
 *
 *  Each part queues small steps, and one step runs at a time. A step added while another runs goes right after it,
 *  so a part reads from top to bottom in the order things happen. */
UCLASS()
class SAWHIMSELFOUT_API AStoryDirector : public AActor
{
	GENERATED_BODY()

public:
	AStoryDirector();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	EStoryBeat GetBeat() const { return Beat; }

	/** The man at the door, before the hunt. */
	AVisitorCharacter* GetGuest() const { return Tom; }

	/** For tests: nothing is left to happen. */
	bool IsDone() const { return Queue.IsEmpty(); }

private:
	// The parts, in order.
	void PlayTitle();
	void PlayTutorial();
	void PlayTape();
	void PlayPacking();
	void PlayMessage();
	void PlayDoor();
	void PlayDoorOpened();
	void PlayDoorOnChain();
	void PlayAlone();
	void PlayTour();
	void PlayGoodbye();
	void PlayLockUp();
	void PlayRealtor();
	void PlayHunt();
	void PlaySurvived();
	void PlayCaught();

	/** Puts the house in the state it should be in when this part starts. */
	void SetTheScene(EStoryBeat From);

	// Steps.
	struct FStep
	{
		TFunction<void()> Start;
		/** Given the seconds since it started. */
		TFunction<bool(float)> IsOver;
	};
	void Add(TFunction<void()> Start, TFunction<bool(float)> IsOver);
	void Do(TFunction<void()> Now);
	void Wait(float Seconds);
	void Until(TFunction<bool()> Condition, float AtMost = 0.f);
	void Line(const FText& Speaker, const FText& Text);
	void Think(const FText& Text);
	/** Message from someone, then time to read it. */
	void Text(const FText& From, const FText& Text, float Seconds = 3.5f);
	void Reply(const FText& Text, float Seconds = 2.5f);
	void Ask(const FText& First, const FText& Second, TFunction<void(bool)> Answer);
	void Aim(const FText& NewObjective);
	/** The tape tears, and it is later. */
	void Tear(const FText& Stamp, TFunction<void()> InTheDark);
	/** Waits until she is in the house, and says so if she isn't. */
	void GetHerInside();
	/** Runs beside the steps until it returns true. */
	void Meanwhile(TFunction<bool(float)> Task);

	void Reach(EStoryBeat NewBeat);
	void Clue(const TCHAR* Name, const FText& Thought);
	void Thought(const FText& Text) const;
	void Sound(const TCHAR* Name, const FVector& Where, float Volume = 1.f, float HowFar = 1600.f) const;
	void Sound2D(const TCHAR* Name, float Volume = 1.f) const;
	void LookThrough(const TCHAR* CameraTag) const;
	void LookThroughHer() const;
	void PutEllen(float PlanX, float PlanY, float Yaw) const;
	void FreezeEllen(bool bFreeze) const;
	void SetLamp(const TCHAR* Name, bool bOn) const;
	void StackBox(int32 Index);
	void OfferBox();
	void AimAtBoxes();
	/** Back from the interview to the house. */
	void EndTape();
	void ShowEndMenu(TFunction<FText()> Say);
	void MeetTom(float PlanX, float PlanY, float Yaw);

	/** Within this many degrees of the middle of her view, this close, with nothing between. */
	bool IsLookingAt(const FVector& Point, float Degrees, float Distance) const;
	bool IsEllenIn(const TCHAR* Room) const;
	float EllenTo(float PlanX, float PlanY) const;

	template <typename ActorType>
	ActorType* Find(const TCHAR* Name) const;
	AStoryItem* Item(const TCHAR* Name) const;
	ADoorActor* Door(const TCHAR* Name) const;
	AEllenCharacter* GetEllen() const;
	AChapterHUD* GetHUD() const;

	UPROPERTY(Transient)
	TObjectPtr<UChapterGame> Game;

	UPROPERTY(Transient)
	TObjectPtr<ANightDirector> Night;

	UPROPERTY(Transient)
	TObjectPtr<AVisitorCharacter> Tom;

	UPROPERTY(Transient)
	TObjectPtr<AStoryItem> Carried;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> TapeSound;

	/** What the lamps in the other rooms leave in the hall, so it is dim and not black while the power is on. */
	UPROPERTY(Transient)
	TObjectPtr<APointLight> HallGlow;

	TArray<FStep> Queue;
	TArray<TFunction<bool(float)>> Tasks;
	int32 InsertAt = 0;
	bool bStarted = false;
	float StepSeconds = 0.f;

	EStoryBeat Beat = EStoryBeat::Tape;
	ENightPhase PhaseBefore = ENightPhase::Evening;
	int32 BoxesStacked = 0;
};
