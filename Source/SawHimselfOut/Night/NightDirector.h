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
	/** The power goes and the hatch opens. */
	PowerCut,
	Hunt,
	/** The police come up the drive, and he runs. */
	Rescue,
	Survived,
	Caught
};

/** Runs the night from the power cut to the hunt to the police. The story decides when it starts and what comes after. */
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

	/** From here on she only has to last this much longer. */
	void HurryHelp(float Seconds);

	/** Seconds of hunt so far. */
	float GetHuntTime() const { return Phase == ENightPhase::Hunt ? PhaseSeconds : 0.f; }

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

	ENightPhase Phase = ENightPhase::Evening;
	float PhaseSeconds = 0.f;
	double NextYardLine = 0.0;
	int32 LinesSaid = 0;
};
