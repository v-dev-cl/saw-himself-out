#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/HUD.h"
#include "InputCoreTypes.h"
#include "ChapterHUD.generated.h"

UENUM(BlueprintType)
enum class EMenuPage : uint8
{
	None,
	Title,
	Pause,
	Options,
	Controls,
	Credits,
	/** After an ending: try again, or stop. */
	Ending
};

class AWalkerCharacter;
class UAudioComponent;
class UFont;
class USoundBase;

/** Everything on screen that is not the house: menus, what people say, the phone, and what to do next. */
UCLASS()
class SAWHIMSELFOUT_API AChapterHUD : public AHUD
{
	GENERATED_BODY()

public:
	AChapterHUD();

	virtual void DrawHUD() override;

	/** What Ellen says to herself. She doesn't interrupt anyone. Does nothing if no player controls this pawn. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	static void ShowThought(const APawn* Pawn, const FText& Text, float Seconds = 4.f);

	/** What someone says, in words and out loud: with this person's mouth, or else in her ear. No speaker means she says it to herself.
	 *  Returns how many seconds it takes. */
	static float ShowLine(const APawn* Pawn, const FText& Speaker, const FText& Text, float Seconds = 0.f, AWalkerCharacter* Mouth = nullptr);

	/** The recording of a line, which is named after its ID in the script. She whispers while somebody is in the house. */
	static USoundBase* FindVoice(const UObject* WorldContext, const FText& Text, FString* Id = nullptr);

	/** Somebody is in the middle of a line. */
	bool IsSpeaking() const;

	/** How long it takes to read this comfortably. */
	static float GetReadingTime(const FText& Text);

	/** What is on screen at the bottom right now, if anything. */
	FText GetThought() const;

	/** What to do now, at the top. Empty hides it. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetObjective(FText Text);
	const FText& GetObjective() const { return Objective; }

	/** Large text in the middle, with a smaller line under it. Hides everything else. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetTitle(FText Text, FText Subtitle);

	/** Two things to say. Answers with true for the first. */
	void Ask(const FText& First, const FText& Second, TFunction<void(bool)> Answer);
	bool IsAsking() const { return (bool)OnAnswer; }
	void AnswerWith(bool bFirst);
	/** Too late to say anything. */
	void CancelAsk() { OnAnswer = nullptr; }

	/** A piece of paper to read. */
	void ShowNote(const FText& Text);
	bool IsShowingNote() const { return !Note.IsEmpty(); }
	void CloseNote();

	/** The date in the corner of the tape. */
	void ShowStamp(const FText& Text, float Seconds = 6.f);

	/** Only a picture to watch: no dot, no phone, only what is said. */
	void SetTapeOnly(bool bOn) { bTapeOnly = bOn; }

	/** Black over everything but the words, from 0 to 1. */
	void SetBlack(float Amount) { Black = Amount; }

	/** Fades to this much black over some seconds. */
	void FadeBlack(float To, float Seconds);

	void OpenMenu(EMenuPage NewPage);
	void CloseMenu();
	EMenuPage GetPage() const { return Page; }

	/** Shown above the choices after an ending. */
	void SetEndingLine(const FText& Text) { EndingLine = Text; }

	/** Gets every key before the game does. Returns true if it was for the screen. */
	bool HandleKey(const FKey& Key, EInputEvent Event);

	/** For tests: the labels on the open page, and choosing one of them. */
	TArray<FString> GetMenuLabels() const;

	/** What everything is drawn on, in pixels. */
	FVector2D GetScreenSize() const { return ScreenSize; }
	bool PickByLabel(const FString& Label);

private:
	struct FMenuItem
	{
		FText Label;
		TFunction<void()> Pick;
		/** Left is -1 and right is 1. */
		TFunction<void(int32)> Change;
		TFunction<FText()> Value;
		FBox2D Area = FBox2D(ForceInit);
	};

	void BuildMenu();
	void BuildOptions();
	void GoBack();
	void MoveChosen(int32 Step);
	void SetMouse(bool bFree);
	void Click(const TCHAR* Sound) const;

	void DrawMenu();
	void DrawControls(float X, float Y);
	void DrawCredits(float X, float Y);
	void DrawBattery();
	void DrawPhone();
	void DrawCaption();
	void DrawChoice();
	void DrawNote();
	void DrawStamp();
	void DrawPrompt();

	/** One size of text for a screen 1080 high. Returns the width it took. */
	float DrawWords(const FString& Text, const FName& Face, float Size, const FVector2D& At, const FLinearColor& Colour, float Centre = 0.f, float Spacing = 0.f);
	TArray<FString> Wrap(const FString& Text, const FName& Face, float Size, float Width) const;
	float Measure(const FString& Text, const FName& Face, float Size) const;
	FSlateFontInfo GetFont(const FName& Face, float Size) const;
	void DrawBox(const FBox2D& Area, const FLinearColor& Colour);

	EMenuPage Page = EMenuPage::None;
	/** Where Back goes from options, controls and credits. */
	EMenuPage Under = EMenuPage::None;
	TArray<FMenuItem> Items;
	int32 Chosen = 0;
	FVector2D LastMouse = FVector2D::ZeroVector;
	/** Pixels per unit of a screen 1080 high. */
	float Unit = 1.f;

	FText Objective;
	double ObjectiveSince = -100.0;
	FText Title;
	FText TitleLine;
	FText Speaker;
	FText Thought;
	double ThoughtEndsAt = 0.0;
	double SpeakingEndsAt = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Speaking;

	FText Stamp;
	double StampEndsAt = 0.0;
	FText Note;
	FText EndingLine;
	FText Answers[2];
	TFunction<void(bool)> OnAnswer;
	bool bTapeOnly = false;
	float Black = 0.f;
	float BlackTarget = 0.f;
	float BlackSpeed = 0.f;
	double BatteryShownUntil = 0.0;
	float BatteryBefore = 1.f;

	UPROPERTY()
	TObjectPtr<UFont> Letters;

	UPROPERTY()
	TObjectPtr<UFont> TypedLetters;

	FVector2D ScreenSize = FVector2D::ZeroVector;
};
