#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightDirector.generated.h"

class AChapterHUD;
class ARescueScene;
class AVisitorCharacter;
class USuspenseComponent;

UENUM(BlueprintType)
enum class ENightPhase : uint8
{
	/** Lights on. Nothing is wrong yet. */
	Evening,
	/** Somebody goes through the house with a flashlight. Only in the story. */
	Burglary,
	/** He is gone, and a deputy comes to look. Only in the story. */
	Visit,
	/** The power goes and the hatch opens. */
	PowerCut,
	Hunt,
	/** The police come up the drive, and he runs. */
	Rescue,
	Survived,
	Caught
};

/** Runs the dangerous parts of the night: the burglary, and the power cut, the hunt and the police. The story decides when they start and
 *  what comes after. Without a story it is one evening, one hunt, and the police. */
UCLASS()
class SAWHIMSELFOUT_API ANightDirector : public AActor
{
	GENERATED_BODY()

public:
	ANightDirector();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The story is in charge: the evening lasts until it says so, and it shows the endings. */
	void LetStoryDecide();

	/** He walks in through the kitchen, or so it looks. */
	void BeginBurglary();

	/** He is gone, and the police are here to look. Happens by itself when the burglary is over. */
	void BeginVisit();

	/** Somebody has been called. She has to last this long from now, and the time is on the screen. */
	void HelpIsComing(float Seconds);

	/** From here on she only has to last this much longer. */
	void HurryHelp(float Seconds);

	/** She has to be quiet. */
	bool IsSomeoneInTheHouse() const { return Phase == ENightPhase::Burglary || Phase == ENightPhase::PowerCut || Phase == ENightPhase::Hunt; }

	/** Seconds of burglary or hunt so far. */
	float GetHuntTime() const { return Phase == ENightPhase::Hunt || Phase == ENightPhase::Burglary ? PhaseSeconds : 0.f; }

	USuspenseComponent* GetSuspense() const { return Suspense; }
	ARescueScene* GetRescue() const { return Rescue; }

	/** Skips the rest of the evening. */
	UFUNCTION(BlueprintCallable, Category = "Night")
	void CutPower();

	UFUNCTION(BlueprintPure, Category = "Night")
	ENightPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "Night")
	AVisitorCharacter* GetVisitor() const { return Visitor; }

	/** Quiet time to look around before the lights go. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night", meta = (ClampMin = "1"))
	float EveningSeconds = 75.f;

	/** From the lights going out to the hatch being fully open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night", meta = (ClampMin = "1"))
	float HeadStartSeconds = 9.f;

	/** How long until help arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night", meta = (ClampMin = "5"))
	float HuntSeconds = 180.f;

	/** As far as she can wander, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night")
	FBox2D Yard = FBox2D(ForceInit);

private:
	void EnterPhase(ENightPhase NewPhase);
	void SendVisitor(const FVector& Where, const FRotator& Facing);
	void ShowHatch() const;
	/** The time left at the top of the screen. Returns true when it has run out. */
	bool CountDown();
	void FinishWith(const FText& Title, const FText& Line);
	void OnCaught();
	void KeepInYard();
	void Say(const FText& Text, float Seconds = 4.5f) const;
	AChapterHUD* GetHUD() const;

	UPROPERTY(VisibleAnywhere, Category = "Night")
	TObjectPtr<USuspenseComponent> Suspense;

	UPROPERTY(Transient)
	TObjectPtr<AVisitorCharacter> Visitor;

	UPROPERTY(Transient)
	TObjectPtr<ARescueScene> Rescue;

	bool bStoryDecides = false;
	bool bHelpIsComing = true;

	ENightPhase Phase = ENightPhase::Evening;
	float PhaseSeconds = 0.f;
	double NextYardLine = 0.0;
	int32 LinesSaid = 0;
};
