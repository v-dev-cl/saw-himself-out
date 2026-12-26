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
class ADeputyCharacter;
class APointLight;
class ASpotLight;
class UAudioComponent;
class AStoryItem;

/** Plays the chapter in design/script.md from the first call to the last word on the radio, and the title screen and tutorial.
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

	/** Deputy Ruiz, whenever he is somewhere near the house. */
	ADeputyCharacter* GetRuiz() const;

	/** For tests: nothing is left to happen. */
	bool IsDone() const { return Queue.IsEmpty(); }

private:
	// The parts, in order.
	void PlayTitle();
	void PlayTutorial();
	void PlayEvening();
	void PlayWindow();
	void PlayDeputy();
	void PlayGlass();
	void PlayHunt();
	void PlaySurvived();
	void PlayCaught();

	/** Puts the house in the state it should be in when this part starts. */
	void SetTheScene(EStoryBeat From);
	/** Everything she does before she goes to bed is done, and the house is dark. */
	void MakeItNight();
	/** The kitchen window is gone, and lies on the back porch. */
	void BreakWindow();
	/** The next morning, dry and gray. */
	void MakeItDay();
	/** What comes in through windows and open doors here. Rooms are far too dark for a camera without it. */
	void ShineDay(float PlanX, float PlanY, float Height, float Candelas) const;
	/** Things she remarks on once, and things that are wrong that evening. Nobody points at those. */
	void WatchHerLook();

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
	/** Black for a moment, and it is later. */
	void Later(const FText& Stamp, TFunction<void()> InTheDark, float DarkSeconds = 1.2f);
	/** Waits until she is in the house, and says so if she isn't. */
	void GetHerInside();
	/** Runs beside the steps until it returns true. */
	void Meanwhile(TFunction<bool(float)> Task);

	void Reach(EStoryBeat NewBeat);
	void Thought(const FText& Text) const;
	void Sound(const TCHAR* Name, const FVector& Where, float Volume = 1.f, float HowFar = 1600.f) const;
	void Sound2D(const TCHAR* Name, float Volume = 1.f) const;
	/** A sound that goes on until it is stopped. */
	UAudioComponent* Loop(const TCHAR* Name, const FVector& Where, float Volume, float HowFar) const;
	void LookThrough(const TCHAR* CameraTag, float BlendSeconds = 0.f) const;
	void LookThroughHer(float BlendSeconds = 0.f) const;
	void PutEllen(float PlanX, float PlanY, float Yaw) const;
	void FreezeEllen(bool bFreeze) const;
	void SetLamp(const TCHAR* Name, bool bOn) const;
	/** Up in her arms, and down again. */
	void PickUp(AStoryItem* What, const FVector& Where = FVector(46.f, 0.f, -56.f), const FRotator& Turn = FRotator::ZeroRotator);
	void PutDown(const FVector& Where, const FRotator& Turn);
	void TapeUp(int32 Index);
	void StackBox(int32 Index);
	void OfferBoxes();
	void AimAtBoxes();
	/** Lets her use this once, and waits until she has. */
	void Chore(const FText& Goal, const TCHAR* ItemName, const FText& Prompt, TFunction<void()> Then);
	void LockUp();
	void ShowEndMenu(TFunction<FText()> Say);

	/** Within this many degrees of the middle of her view, this close, with nothing between. Slack is how far in front of it, in cm, something may
	 *  be in the way: most things are plain boxes as far as this can tell. */
	bool IsLookingAt(const FVector& Point, float Degrees, float Distance, float Slack = 25.f) const;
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

	/** Ruiz in the last scene. On the night itself, he comes with the police car. */
	UPROPERTY(Transient)
	TObjectPtr<ADeputyCharacter> Officer;

	UPROPERTY(Transient)
	TObjectPtr<AStoryItem> Carried;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Soup;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Washing;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WindowRain;

	/** Her flashlight, while she leans out of the window. */
	UPROPERTY(Transient)
	TObjectPtr<ASpotLight> Beam;

	/** What the lamps in the other rooms leave in the hall, so it is dim and not black while the power is on. */
	UPROPERTY(Transient)
	TObjectPtr<APointLight> HallGlow;

	/** The same for her bedroom at night. */
	UPROPERTY(Transient)
	TObjectPtr<APointLight> NightGlow;

	TArray<FStep> Queue;
	TArray<TFunction<bool(float)>> Tasks;
	int32 InsertAt = 0;
	bool bStarted = false;
	float StepSeconds = 0.f;

	EStoryBeat Beat = EStoryBeat::Evening;
	ENightPhase PhaseBefore = ENightPhase::Evening;
	int32 BoxesStacked = 0;
	bool bWindowBroken = false;
	bool bRugTurned = false;
	/** He has said the one thing he says. */
	bool bHeSpoke = false;
};
