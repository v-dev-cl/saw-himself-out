#include "UI/ChapterHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/ChapterGame.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/AudioComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Night/NightDirector.h"
#include "Night/WalkerCharacter.h"
#include "Player/EllenCharacter.h"
#include "Player/PhoneComponent.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "ChapterHUD"

namespace
{
	const FName Plain("Regular"), Thin("Light"), Slanted("Italic"), Strong("Bold"), Typed("Mono");
	const FLinearColor Paper(0.86f, 0.83f, 0.74f), Faint(0.50f, 0.48f, 0.42f), Warn(0.62f, 0.07f, 0.05f);

	FLinearColor Fade(FLinearColor Colour, float Alpha)
	{
		Colour.A *= Alpha;
		return Colour;
	}
}

static AChapterHUD* GetHUDOf(const APawn* Pawn)
{
	const APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	return Player ? Cast<AChapterHUD>(Player->GetHUD()) : nullptr;
}

float AChapterHUD::GetReadingTime(const FText& Text)
{
	return FMath::Max(2.2f, 1.1f + 0.055f * Text.ToString().Len());
}

USoundBase* AChapterHUD::FindVoice(const UObject* WorldContext, const FText& Text, FString* Id)
{
	const FString Name = FTextInspector::GetKey(Text).Get(FString()).Replace(TEXT("."), TEXT("_"));
	if (Id)
	{
		*Id = Name;
	}
	if (Name.IsEmpty() || Name.Contains(TEXT(" ")))
	{
		return nullptr;
	}
	const auto Load = [](const FString& File)
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/Voices/V_%s.V_%s"), *File, *File), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	const ANightDirector* Night = Cast<ANightDirector>(UGameplayStatics::GetActorOfClass(WorldContext, ANightDirector::StaticClass()));
	USoundBase* Whisper = Night && Night->IsSomeoneInTheHouse() ? Load(Name + TEXT("_w")) : nullptr;
	return Whisper ? Whisper : Load(Name);
}

bool AChapterHUD::IsSpeaking() const
{
	return GetWorld()->GetTimeSeconds() < SpeakingEndsAt;
}

void AChapterHUD::ShowThought(const APawn* Pawn, const FText& Text, float Seconds)
{
	const AChapterHUD* HUD = GetHUDOf(Pawn);
	if (HUD && (Text.IsEmpty() || !HUD->IsSpeaking()))
	{
		ShowLine(Pawn, FText::GetEmpty(), Text, Seconds);
	}
}

float AChapterHUD::ShowLine(const APawn* Pawn, const FText& Speaker, const FText& Text, float Seconds, AWalkerCharacter* Mouth)
{
	AChapterHUD* HUD = GetHUDOf(Pawn);
	if (!HUD)
	{
		return 0.f;
	}
	FString Id;
	USoundBase* Voice = FindVoice(Pawn, Text, &Id);
	const float Takes = Voice ? Voice->GetDuration() + 0.25f : Seconds > 0.f ? Seconds : GetReadingTime(Text);
	const double Now = HUD->GetWorld()->GetTimeSeconds();
	HUD->Speaker = Speaker;
	HUD->Thought = Text;
	HUD->ThoughtEndsAt = Now + Takes;
	HUD->SpeakingEndsAt = Voice ? Now + Takes : 0.0;
	if (HUD->Speaking && HUD->Speaking->IsPlaying())
	{
		HUD->Speaking->FadeOut(0.08f, 0.f);
	}
	HUD->Speaking = nullptr;
	if (Voice && Mouth)
	{
		Mouth->Say(Id, Voice);
	}
	else if (Voice)
	{
		HUD->Speaking = UGameplayStatics::SpawnSound2D(HUD, Voice, 1.2f);
	}
	return Takes;
}

FText AChapterHUD::GetThought() const
{
	return GetWorld()->GetTimeSeconds() < ThoughtEndsAt ? Thought : FText::GetEmpty();
}

void AChapterHUD::SetObjective(FText Text)
{
	// A countdown in the same sentence is not a new objective.
	if (Text.ToString().Left(12) != Objective.ToString().Left(12))
	{
		ObjectiveSince = GetWorld()->GetTimeSeconds();
	}
	Objective = MoveTemp(Text);
}

void AChapterHUD::SetTitle(FText Text, FText Subtitle)
{
	Title = MoveTemp(Text);
	TitleLine = MoveTemp(Subtitle);
}

void AChapterHUD::ShowStamp(const FText& Text, float Seconds)
{
	Stamp = Text;
	StampEndsAt = GetWorld()->GetTimeSeconds() + Seconds;
}

void AChapterHUD::FadeBlack(float To, float Seconds)
{
	BlackTarget = To;
	BlackSpeed = 1.f / FMath::Max(Seconds, 0.01f);
}

void AChapterHUD::Ask(const FText& First, const FText& Second, TFunction<void(bool)> Answer)
{
	Answers[0] = First;
	Answers[1] = Second;
	OnAnswer = MoveTemp(Answer);
}

void AChapterHUD::AnswerWith(bool bFirst)
{
	if (OnAnswer)
	{
		const TFunction<void(bool)> Answer = MoveTemp(OnAnswer);
		OnAnswer = nullptr;
		Click(TEXT("Menu_Pick"));
		Answer(bFirst);
	}
}

void AChapterHUD::ShowNote(const FText& Text)
{
	Note = Text;
	Click(TEXT("Paper"));
}

void AChapterHUD::CloseNote()
{
	Note = FText::GetEmpty();
	Click(TEXT("Paper"));
}

void AChapterHUD::Click(const TCHAR* Sound) const
{
	UGameplayStatics::PlaySound2D(this, LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Sound, Sound)), 0.6f, 1.f, 0.f, nullptr, nullptr, /*bIsUISound=*/true);
}

// Menus

void AChapterHUD::SetMouse(bool bFree)
{
	APlayerController* Player = GetOwningPlayerController();
	if (!Player)
	{
		return;
	}
	Player->SetShowMouseCursor(bFree);
	if (bFree)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Player->SetInputMode(Mode);
	}
	else
	{
		Player->SetInputMode(FInputModeGameOnly());
	}
}

void AChapterHUD::OpenMenu(EMenuPage NewPage)
{
	const bool bDeeper = NewPage == EMenuPage::Options || NewPage == EMenuPage::Controls || NewPage == EMenuPage::Credits;
	if (bDeeper && (Page == EMenuPage::Title || Page == EMenuPage::Pause))
	{
		Under = Page;
	}
	Page = NewPage;
	Chosen = 0;
	BuildMenu();
	SetMouse(true);
	if (Page == EMenuPage::Pause)
	{
		GetOwningPlayerController()->SetPause(true);
	}
}

void AChapterHUD::CloseMenu()
{
	Page = Under = EMenuPage::None;
	Items.Reset();
	SetMouse(false);
	GetOwningPlayerController()->SetPause(false);
}

void AChapterHUD::GoBack()
{
	Click(TEXT("Menu_Pick"));
	if (Page == EMenuPage::Pause)
	{
		CloseMenu();
	}
	else if (Page != EMenuPage::Title && Page != EMenuPage::Ending)
	{
		if (const UChapterGame* Game = UChapterGame::Get(this))
		{
			Game->SaveOptions();
		}
		const EMenuPage Back = Under;
		Under = EMenuPage::None;
		OpenMenu(Back);
	}
}

void AChapterHUD::BuildMenu()
{
	Items.Reset();
	UChapterGame* Game = UChapterGame::Get(this);
	const auto Add = [this](const FText& Label, TFunction<void()> Pick)
	{
		FMenuItem& Item = Items.AddDefaulted_GetRef();
		Item.Label = Label;
		Item.Pick = MoveTemp(Pick);
	};
	const auto Quit = [this] { UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, /*bIgnorePlatformRestrictions=*/false); };
	const auto Again = [Game] { Game->Begin(EChapterStart::Story, Game->GetSave()->bHasCheckpoint ? Game->GetSave()->Checkpoint : EStoryBeat::Evening); };
	if (!Game)
	{
		Add(LOCTEXT("Exit", "Exit"), Quit);
		return;
	}

	switch (Page)
	{
	case EMenuPage::Title:
		if (Game->GetSave()->bHasCheckpoint)
		{
			Add(LOCTEXT("Continue", "Continue"), [Game, Again] { Game->Facts = Game->GetSave()->Facts; Again(); });
		}
		Add(LOCTEXT("Start", "Start"), [Game] { Game->Begin(EChapterStart::Story, EStoryBeat::Evening); });
		Add(LOCTEXT("Skip", "Skip to the night"), [Game] { Game->Facts = FStoryFacts(); Game->Begin(EChapterStart::Story, EStoryBeat::Window); });
		Add(LOCTEXT("Tutorial", "Tutorial"), [Game] { Game->Begin(EChapterStart::Tutorial); });
		Add(LOCTEXT("Options", "Options"), [this] { OpenMenu(EMenuPage::Options); });
		Add(LOCTEXT("ControlsPage", "Controls"), [this] { OpenMenu(EMenuPage::Controls); });
		Add(LOCTEXT("Credits", "Credits"), [this] { OpenMenu(EMenuPage::Credits); });
		Add(LOCTEXT("Exit", "Exit"), Quit);
		break;

	case EMenuPage::Pause:
		Add(LOCTEXT("Resume", "Continue"), [this] { CloseMenu(); });
		if (Game->GetStart() == EChapterStart::Story && Game->GetSave()->bHasCheckpoint)
		{
			Add(LOCTEXT("Checkpoint", "Back to the last checkpoint"), [Game, Again] { Game->Facts = Game->GetSave()->Facts; Again(); });
		}
		Add(LOCTEXT("Options", "Options"), [this] { OpenMenu(EMenuPage::Options); });
		Add(LOCTEXT("ControlsPage", "Controls"), [this] { OpenMenu(EMenuPage::Controls); });
		Add(LOCTEXT("ToTitle", "Leave to the title screen"), [Game] { Game->Begin(EChapterStart::Title); });
		Add(LOCTEXT("Exit", "Exit"), Quit);
		break;

	case EMenuPage::Ending:
		Add(LOCTEXT("Again", "Try the night again"), [Game, Again] { Game->Facts = Game->GetSave()->Facts; Again(); });
		Add(LOCTEXT("ToTitleShort", "Title screen"), [Game] { Game->Begin(EChapterStart::Title); });
		Add(LOCTEXT("Exit", "Exit"), Quit);
		break;

	case EMenuPage::Options:
		BuildOptions();
		Add(LOCTEXT("Back", "Back"), [this] { GoBack(); });
		break;

	case EMenuPage::Controls:
	case EMenuPage::Credits:
		Add(LOCTEXT("Back", "Back"), [this] { GoBack(); });
		break;

	default:
		break;
	}
}

void AChapterHUD::BuildOptions()
{
	UChapterGame* Game = UChapterGame::Get(this);
	UChapterSave* Save = Game->GetSave();
	const auto Add = [this, Game](const FText& Label, TFunction<FText()> Value, TFunction<void(int32)> Change)
	{
		FMenuItem& Item = Items.AddDefaulted_GetRef();
		Item.Label = Label;
		Item.Value = MoveTemp(Value);
		Item.Change = [Game, Change](int32 Step) { Change(Step); Game->ApplyOptions(); };
		Item.Pick = nullptr;
	};
	const auto Percent = [](float Amount) { return FText::AsNumber(FMath::RoundToInt32(Amount * 100.f)); };
	const auto Switch = [](bool bOn) { return bOn ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); };
	const auto Nudge = [](float& Amount, float By, float Min, float Max) { Amount = FMath::Clamp(FMath::RoundToFloat((Amount + By) * 20.f) / 20.f, Min, Max); };

	Add(LOCTEXT("Volume", "Volume"), [Save, Percent] { return Percent(Save->Volume); }, [Save, Nudge](int32 Step) { Nudge(Save->Volume, 0.1f * Step, 0.f, 1.f); });
	Add(LOCTEXT("Music", "Music"), [Save, Percent] { return Percent(Save->Music); }, [Save, Nudge](int32 Step) { Nudge(Save->Music, 0.1f * Step, 0.f, 1.f); });
	Add(LOCTEXT("MouseSpeed", "Mouse speed"), [Save, Percent] { return Percent(Save->MouseSpeed); }, [Save, Nudge](int32 Step) { Nudge(Save->MouseSpeed, 0.1f * Step, 0.1f, 3.f); });
	Add(LOCTEXT("Invert", "Invert mouse"), [Save, Switch] { return Switch(Save->bInvertMouse); }, [Save](int32) { Save->bInvertMouse = !Save->bInvertMouse; });
	Add(LOCTEXT("Brightness", "Brightness"), [Save] { return FText::FromString(FString::Printf(TEXT("%+.2f"), Save->Brightness)); }, [Save, Nudge](int32 Step) { Nudge(Save->Brightness, 0.25f * Step, -1.f, 2.f); });
	Add(LOCTEXT("Quality", "Graphics"), []
	{
		const FText Names[] = {LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High"), LOCTEXT("Best", "Best")};
		const int32 Level = GetDefault<UGameUserSettings>()->GetOverallScalabilityLevel();
		const int32 Real = UGameUserSettings::GetGameUserSettings() ? UGameUserSettings::GetGameUserSettings()->GetOverallScalabilityLevel() : Level;
		return Names[Real < 0 ? 3 : FMath::Clamp(Real, 0, 3)];
	}, [](int32 Step)
	{
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			const int32 Level = Settings->GetOverallScalabilityLevel() < 0 ? 3 : Settings->GetOverallScalabilityLevel();
			Settings->SetOverallScalabilityLevel((FMath::Clamp(Level, 0, 3) + Step + 4) % 4);
			Settings->ApplyNonResolutionSettings();
			Settings->SaveSettings();
		}
	});
	Add(LOCTEXT("Screen", "Screen"), []
	{
		const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		return Settings && Settings->GetFullscreenMode() == EWindowMode::Windowed ? LOCTEXT("Window", "Window") : LOCTEXT("FullScreen", "Full screen");
	}, [](int32)
	{
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings(); Settings && !GIsEditor)
		{
			const bool bToWindow = Settings->GetFullscreenMode() != EWindowMode::Windowed;
			const FIntPoint Desktop = Settings->GetDesktopResolution();
			Settings->SetFullscreenMode(bToWindow ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
			Settings->SetScreenResolution(bToWindow ? FIntPoint(Desktop.X * 3 / 4, Desktop.Y * 3 / 4) : Desktop);
			Settings->ApplySettings(/*bCheckForCommandLineOverrides=*/false);
		}
	});
	Add(LOCTEXT("TapeLook", "Worn tape effect"), [Save, Switch] { return Switch(Save->bTapeEffect); }, [Save](int32) { Save->bTapeEffect = !Save->bTapeEffect; });
}

void AChapterHUD::MoveChosen(int32 Step)
{
	if (!Items.IsEmpty())
	{
		Chosen = (Chosen + Step + Items.Num()) % Items.Num();
		Click(TEXT("Menu_Move"));
	}
}

TArray<FString> AChapterHUD::GetMenuLabels() const
{
	TArray<FString> Labels;
	for (const FMenuItem& Item : Items)
	{
		Labels.Add(Item.Label.ToString());
	}
	return Labels;
}

bool AChapterHUD::PickByLabel(const FString& Label)
{
	const int32 Found = GetMenuLabels().Find(Label);
	if (Found == INDEX_NONE)
	{
		return false;
	}
	Chosen = Found;
	return HandleKey(EKeys::Enter, IE_Pressed);
}

bool AChapterHUD::HandleKey(const FKey& Key, EInputEvent Event)
{
	if (Event != IE_Pressed && Event != IE_Repeat)
	{
		return false;
	}
	const bool bEscape = Key == EKeys::Escape || Key == EKeys::P;
	if (Page != EMenuPage::None)
	{
		const bool bMouse = Key == EKeys::LeftMouseButton;
		const bool bPick = bMouse || Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::E;
		if (bEscape || Key == EKeys::RightMouseButton || Key == EKeys::BackSpace)
		{
			GoBack();
		}
		else if (Key == EKeys::Up || Key == EKeys::W)
		{
			MoveChosen(-1);
		}
		else if (Key == EKeys::Down || Key == EKeys::S)
		{
			MoveChosen(1);
		}
		else if (Items.IsValidIndex(Chosen) && (bPick || Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Right || Key == EKeys::D))
		{
			if (bMouse && !Items[Chosen].Area.IsInside(LastMouse))
			{
				return true;
			}
			// Copied, because picking often replaces the whole menu.
			const TFunction<void()> Pick = Items[Chosen].Pick;
			const TFunction<void(int32)> Change = Items[Chosen].Change;
			if (Change)
			{
				Click(TEXT("Menu_Move"));
				Change(Key == EKeys::Left || Key == EKeys::A ? -1 : 1);
			}
			else if (Pick && bPick)
			{
				Click(TEXT("Menu_Pick"));
				Pick();
			}
		}
		return true;
	}
	if (IsShowingNote())
	{
		if (bEscape || Key == EKeys::E || Key == EKeys::LeftMouseButton || Key == EKeys::Enter || Key == EKeys::SpaceBar)
		{
			CloseNote();
			return true;
		}
	}
	if (IsAsking() && (Key == EKeys::One || Key == EKeys::NumPadOne || Key == EKeys::Two || Key == EKeys::NumPadTwo))
	{
		AnswerWith(Key == EKeys::One || Key == EKeys::NumPadOne);
		return true;
	}
	if (bEscape)
	{
		Click(TEXT("Menu_Pick"));
		OpenMenu(EMenuPage::Pause);
		return true;
	}
	return false;
}

// Drawing

AChapterHUD::AChapterHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	static ConstructorHelpers::FObjectFinder<UFont> Droid(TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono"));
	Letters = Roboto.Object;
	TypedLetters = Droid.Object;
}

FSlateFontInfo AChapterHUD::GetFont(const FName& Face, float Size) const
{
	// Font sizes are in points, at 96 dots to the inch. The canvas only draws fonts that are assets.
	return FSlateFontInfo(Face == Typed ? TypedLetters : Letters, FMath::Max(6.f, FMath::RoundToFloat(Size * Unit * 0.75f)), Face);
}

float AChapterHUD::Measure(const FString& Text, const FName& Face, float Size) const
{
	if (!FSlateApplication::IsInitialized())
	{
		return Text.Len() * Size * Unit * 0.5f;
	}
	return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, GetFont(Face, Size))).X;
}

TArray<FString> AChapterHUD::Wrap(const FString& Text, const FName& Face, float Size, float Width) const
{
	TArray<FString> Lines, Paragraphs;
	Text.ParseIntoArray(Paragraphs, TEXT("\n"), /*InCullEmpty=*/false);
	for (const FString& Paragraph : Paragraphs)
	{
		TArray<FString> Words;
		Paragraph.ParseIntoArray(Words, TEXT(" "));
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && Measure(Longer, Face, Size) > Width)
			{
				Lines.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Longer;
			}
		}
		Lines.Add(Line);
	}
	return Lines;
}

float AChapterHUD::DrawWords(const FString& Text, const FName& Face, float Size, const FVector2D& At, const FLinearColor& Colour, float Centre, float Spacing)
{
	const float Gap = Spacing * Unit;
	const float Width = Measure(Text, Face, Size) + Gap * FMath::Max(0, Text.Len() - 1);
	FVector2D Where(FMath::RoundToFloat(At.X - Width * Centre), FMath::RoundToFloat(At.Y));
	const auto Draw = [&](const FString& Part)
	{
		FCanvasTextItem Item(Where, FText::FromString(Part), GetFont(Face, Size), Colour);
		Item.BlendMode = SE_BLEND_Translucent;
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f * Colour.A), FVector2D(FMath::Max(1.f, 1.5f * Unit)));
		Canvas->DrawItem(Item);
	};
	if (Spacing == 0.f)
	{
		Draw(Text);
		return Width;
	}
	for (int32 i = 0; i < Text.Len(); ++i)
	{
		const FString Letter = Text.Mid(i, 1);
		Draw(Letter);
		Where.X += Measure(Letter, Face, Size) + Gap;
	}
	return Width;
}

void AChapterHUD::DrawBox(const FBox2D& Area, const FLinearColor& Colour)
{
	FCanvasTileItem Tile(Area.Min, Area.GetSize(), Colour);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void AChapterHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	Unit = Canvas->ClipY / 1080.f;
	ScreenSize = FVector2D(Canvas->ClipX, Canvas->ClipY);
	const FBox2D Screen(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY));

	if (BlackSpeed > 0.f)
	{
		Black = FMath::FInterpConstantTo(Black, BlackTarget, GetWorld()->GetDeltaSeconds(), BlackSpeed);
	}
	if (Page != EMenuPage::None)
	{
		if (Black > 0.f)
		{
			DrawBox(Screen, FLinearColor(0.f, 0.f, 0.f, Black));
		}
		DrawMenu();
		return;
	}
	if (Black > 0.f)
	{
		DrawBox(Screen, FLinearColor(0.f, 0.f, 0.f, Black));
	}
	if (!Title.IsEmpty())
	{
		DrawWords(Title.ToString(), Thin, 62.f, FVector2D(Canvas->ClipX / 2.f, Canvas->ClipY * 0.41f), Paper, 0.5f);
		DrawWords(TitleLine.ToString(), Plain, 28.f, FVector2D(Canvas->ClipX / 2.f, Canvas->ClipY * 0.52f), Faint, 0.5f);
		return;
	}
	if (!bTapeOnly && Black < 0.5f)
	{
		DrawPrompt();
		DrawBattery();
		DrawPhone();
		if (!Objective.IsEmpty())
		{
			// Bright when it is new, then out of the way.
			const float Age = GetWorld()->GetTimeSeconds() - ObjectiveSince;
			const float Alpha = FMath::Clamp(Age * 2.f, 0.f, 1.f) * FMath::GetMappedRangeValueClamped(FVector2D(6.f, 9.f), FVector2D(1.f, 0.62f), Age);
			DrawWords(Objective.ToString(), Plain, 25.f, FVector2D(Canvas->ClipX / 2.f, 50.f * Unit), Fade(Paper, Alpha), 0.5f);
		}
	}
	DrawStamp();
	DrawCaption();
	DrawChoice();
	DrawNote();
}

void AChapterHUD::DrawPrompt()
{
	const APawn* Pawn = GetOwningPawn();
	const UInteractionComponent* Interaction = Pawn ? Pawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	const FText Prompt = Interaction && !IsShowingNote() ? Interaction->GetPrompt() : FText::GetEmpty();
	const float Dot = (Prompt.IsEmpty() ? 4.f : 9.f) * Unit;
	const FVector2D Middle(Canvas->ClipX / 2.f, Canvas->ClipY / 2.f);
	DrawBox(FBox2D(Middle - Dot / 2.f, Middle + Dot / 2.f), FLinearColor(1.f, 1.f, 1.f, Prompt.IsEmpty() ? 0.35f : 0.9f));
	if (!Prompt.IsEmpty())
	{
		const FText Second = Interaction->GetSecondaryPrompt();
		const FText Line = Second.IsEmpty() ? FText::Format(LOCTEXT("Prompt", "[E]  {0}"), Prompt)
			: FText::Format(LOCTEXT("TwoPrompts", "[E]  {0}        [R]  {1}"), Prompt, Second);
		DrawWords(Line.ToString(), Plain, 26.f, Middle + FVector2D(0.f, 44.f * Unit), Paper, 0.5f);
	}
}

void AChapterHUD::DrawCaption()
{
	const FText Text = GetThought();
	if (Text.IsEmpty())
	{
		return;
	}
	const bool bThought = Speaker.IsEmpty();
	const FName Face = bThought ? Slanted : Plain;
	constexpr float Size = 31.f, Row = 42.f;
	const TArray<FString> Lines = Wrap(Text.ToString(), Face, Size, Canvas->ClipX * 0.56f);
	float Y = Canvas->ClipY - (150.f + Row * Lines.Num()) * Unit;
	// Can't be seen at night, and by day it is what makes the words readable.
	float Widest = 0.f;
	for (const FString& Line : Lines)
	{
		Widest = FMath::Max(Widest, Measure(Line, Face, Size));
	}
	const FVector2D Half(Widest / 2.f + 20.f * Unit, 0.f), Top(Canvas->ClipX / 2.f, Y - (bThought ? 8.f : 38.f) * Unit);
	DrawBox(FBox2D(Top - Half, FVector2D(Top.X + Half.X, Y + (Row * Lines.Num() + 6.f) * Unit)), FLinearColor(0.f, 0.f, 0.f, 0.45f));
	if (!bThought)
	{
		DrawWords(Speaker.ToString(), Strong, 20.f, FVector2D(Canvas->ClipX / 2.f, Y - 30.f * Unit), Faint, 0.5f, 4.f);
	}
	for (const FString& Line : Lines)
	{
		DrawWords(Line, Face, Size, FVector2D(Canvas->ClipX / 2.f, Y), Paper, 0.5f);
		Y += Row * Unit;
	}
}

void AChapterHUD::DrawChoice()
{
	if (!IsAsking())
	{
		return;
	}
	float Y = Canvas->ClipY * 0.60f;
	for (int32 i = 0; i < 2; ++i)
	{
		const FString Line = FString::Printf(TEXT("[%d]  %s"), i + 1, *Answers[i].ToString());
		const float Half = Measure(Line, Plain, 29.f) / 2.f + 26.f * Unit;
		DrawBox(FBox2D(FVector2D(Canvas->ClipX / 2.f - Half, Y - 9.f * Unit), FVector2D(Canvas->ClipX / 2.f + Half, Y + 45.f * Unit)), FLinearColor(0.f, 0.f, 0.f, 0.62f));
		DrawWords(Line, Plain, 29.f, FVector2D(Canvas->ClipX / 2.f, Y), Paper, 0.5f);
		Y += 66.f * Unit;
	}
}

void AChapterHUD::DrawNote()
{
	if (!IsShowingNote())
	{
		return;
	}
	DrawBox(FBox2D(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY)), FLinearColor(0.f, 0.f, 0.f, 0.6f));
	const float Width = 640.f * Unit;
	const TArray<FString> Lines = Wrap(Note.ToString(), Slanted, 32.f, Width - 110.f * Unit);
	const float Height = (150.f + 48.f * Lines.Num()) * Unit;
	const FVector2D Corner((Canvas->ClipX - Width) / 2.f, (Canvas->ClipY - Height) / 2.f);
	DrawBox(FBox2D(Corner, Corner + FVector2D(Width, Height)), FLinearColor(0.55f, 0.49f, 0.33f, 1.f));
	float Y = Corner.Y + 60.f * Unit;
	for (const FString& Line : Lines)
	{
		FCanvasTextItem Item(FVector2D(Corner.X + 55.f * Unit, Y), FText::FromString(Line), GetFont(Slanted, 32.f), FLinearColor(0.02f, 0.025f, 0.09f));
		Canvas->DrawItem(Item);
		Y += 48.f * Unit;
	}
	DrawWords(LOCTEXT("PutBack", "[E]  Put it back").ToString(), Plain, 24.f, FVector2D(Canvas->ClipX / 2.f, Corner.Y + Height + 26.f * Unit), Paper, 0.5f);
}

void AChapterHUD::DrawStamp()
{
	const float Left = StampEndsAt - GetWorld()->GetTimeSeconds();
	if (Left <= 0.f)
	{
		return;
	}
	const FLinearColor White(0.92f, 0.92f, 0.95f, 0.92f * FMath::Min(Left, 1.f));
	const float X = 74.f * Unit;
	float Y = Canvas->ClipY - 118.f * Unit;
	TArray<FString> Lines;
	Stamp.ToString().ParseIntoArray(Lines, TEXT("\n"));
	Y -= 42.f * Unit * (Lines.Num() - 1);
	for (const FString& Line : Lines)
	{
		DrawWords(Line, Typed, 34.f, FVector2D(X, Y), White);
		Y += 42.f * Unit;
	}
	DrawWords(TEXT("PLAY"), Typed, 34.f, FVector2D(X, 62.f * Unit), White);
}

void AChapterHUD::DrawPhone()
{
	const AEllenCharacter* Ellen = Cast<AEllenCharacter>(GetOwningPawn());
	const UPhoneComponent* Phone = Ellen ? Ellen->GetPhone() : nullptr;
	if (!Phone || !Phone->IsShown())
	{
		return;
	}
	// On a call it is at her ear, and only the name matters.
	const bool bOnlyCall = !Phone->ShowsMessages();
	const float Width = 372.f * Unit, Height = (bOnlyCall ? 76.f : 520.f) * Unit, Edge = 16.f * Unit;
	const FVector2D Corner(Canvas->ClipX - Width - 56.f * Unit, Canvas->ClipY - Height - 96.f * Unit);
	DrawBox(FBox2D(Corner, Corner + FVector2D(Width, Height)), FLinearColor(0.008f, 0.008f, 0.010f, 0.97f));
	const FBox2D Glass(Corner + Edge, Corner + FVector2D(Width - Edge, Height - Edge));
	DrawBox(Glass, FLinearColor(0.030f, 0.042f, 0.052f, 1.f));
	DrawBox(FBox2D(Glass.Min, FVector2D(Glass.Max.X, Glass.Min.Y + 44.f * Unit)), FLinearColor(0.055f, 0.085f, 0.11f, 1.f));
	const FLinearColor Lit(0.72f, 0.82f, 0.88f), Dull(0.30f, 0.38f, 0.42f);
	DrawWords((Phone->Call.IsEmpty() ? LOCTEXT("Messages", "Messages") : Phone->Call).ToString(), Plain, 21.f, Glass.Min + FVector2D(14.f, 9.f) * Unit, Lit);
	const FText State = Phone->IsSilenced() ? LOCTEXT("Silent", "SILENT") : LOCTEXT("Loud", "RING");
	DrawWords(State.ToString(), Strong, 17.f, FVector2D(Glass.Max.X - 14.f * Unit, Glass.Min.Y + 12.f * Unit), Phone->IsSilenced() ? Dull : FLinearColor(0.85f, 0.45f, 0.10f), 1.f);

	if (bOnlyCall)
	{
		return;
	}
	// Newest at the bottom, as many as fit.
	float Y = Glass.Max.Y - 14.f * Unit;
	const TArray<FPhoneMessage>& Messages = Phone->GetMessages();
	const float Bubble = (Glass.GetSize().X - 28.f * Unit) * 0.86f;
	for (int32 i = Messages.Num() - 1; i >= 0; --i)
	{
		const FPhoneMessage& Message = Messages[i];
		const TArray<FString> Lines = Wrap(Message.Text.ToString(), Plain, 21.f, Bubble - 24.f * Unit);
		const bool bName = !Message.bMine && (i == 0 || Messages[i - 1].bMine || !Messages[i - 1].From.EqualTo(Message.From));
		const float Tall = (18.f + 27.f * Lines.Num()) * Unit;
		if (Y - Tall - (bName ? 26.f * Unit : 0.f) < Glass.Min.Y + 50.f * Unit)
		{
			break;
		}
		const float X = Message.bMine ? Glass.Max.X - 14.f * Unit - Bubble : Glass.Min.X + 14.f * Unit;
		DrawBox(FBox2D(FVector2D(X, Y - Tall), FVector2D(X + Bubble, Y)), Message.bMine ? FLinearColor(0.035f, 0.10f, 0.13f) : FLinearColor(0.085f, 0.095f, 0.10f));
		for (int32 Line = 0; Line < Lines.Num(); ++Line)
		{
			DrawWords(Lines[Line], Plain, 21.f, FVector2D(X + 12.f * Unit, Y - Tall + (8.f + 27.f * Line) * Unit), Lit);
		}
		Y -= Tall;
		if (bName)
		{
			Y -= 25.f * Unit;
			DrawWords(Message.From.ToString(), Strong, 17.f, FVector2D(X, Y), Dull);
		}
		Y -= 11.f * Unit;
	}
	const FText Hint = Phone->IsSilenced() ? LOCTEXT("Unsilence", "Hold [V] to turn the ringer on") : LOCTEXT("Silence", "Hold [V] to silence the phone");
	const FVector2D Below(Corner.X + Width / 2.f, Corner.Y + Height + 12.f * Unit);
	DrawWords(Hint.ToString(), Plain, 22.f, Below, Paper, 0.5f);
	if (const float Hold = Phone->GetHold(); Hold > 0.f)
	{
		DrawBox(FBox2D(FVector2D(Corner.X, Below.Y + 32.f * Unit), FVector2D(Corner.X + Width * Hold, Below.Y + 37.f * Unit)), Paper);
	}
}

void AChapterHUD::DrawBattery()
{
	const AEllenCharacter* Ellen = Cast<AEllenCharacter>(GetOwningPawn());
	if (!Ellen)
	{
		return;
	}
	// Only there while it matters: the light is on, or she just found batteries.
	const float Charge = Ellen->GetBattery();
	if (Ellen->IsFlashlightOn() || Charge != BatteryBefore)
	{
		BatteryShownUntil = GetWorld()->GetTimeSeconds() + 2.5;
	}
	BatteryBefore = Charge;
	const float Left = BatteryShownUntil - GetWorld()->GetTimeSeconds();
	if (Left <= 0.f)
	{
		return;
	}
	const FVector2D Size(66.f * Unit, 27.f * Unit);
	const FVector2D Corner(54.f * Unit, Canvas->ClipY - Size.Y - 45.f * Unit);
	const float Line = 3.f * Unit;
	const FLinearColor Colour = Fade(Charge < 0.25f ? Warn : FLinearColor(0.8f, 0.78f, 0.7f), 0.75f * FMath::Min(Left, 1.f));
	const auto Bar = [&](float X, float Y, float W, float H) { DrawBox(FBox2D(Corner + FVector2D(X, Y), Corner + FVector2D(X + W, Y + H)), Colour); };
	Bar(0.f, 0.f, Size.X, Line);
	Bar(0.f, Size.Y - Line, Size.X, Line);
	Bar(0.f, Line, Line, Size.Y - 2.f * Line);
	Bar(Size.X - Line, Line, Line, Size.Y - 2.f * Line);
	Bar(Size.X, Size.Y * 0.3f, Line * 1.5f, Size.Y * 0.4f);
	Bar(Line * 2.f, Line * 2.f, (Size.X - Line * 4.f) * Charge, Size.Y - Line * 4.f);
}

void AChapterHUD::DrawMenu()
{
	const bool bTitle = Page == EMenuPage::Title || (Under == EMenuPage::Title);
	const float Left = 130.f * Unit;
	// Dark on the left, where the words are, and the house on the right.
	if (bTitle)
	{
		constexpr int32 Bands = 48;
		const float Reach = Canvas->ClipX * (Page == EMenuPage::Title ? 0.56f : 0.92f);
		for (int32 i = 0; i < Bands; ++i)
		{
			const float A = static_cast<float>(i) / Bands;
			DrawBox(FBox2D(FVector2D(FMath::RoundToFloat(Reach * i / Bands), 0.f), FVector2D(FMath::RoundToFloat(Reach * (i + 1) / Bands), Canvas->ClipY)), FLinearColor(0.f, 0.f, 0.f, 0.82f * (1.f - A * A)));
		}
	}
	else
	{
		DrawBox(FBox2D(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY)), FLinearColor(0.f, 0.f, 0.f, Page == EMenuPage::Ending ? 1.f : 0.84f));
	}

	FText Heading;
	switch (Page)
	{
	case EMenuPage::Title: break;
	case EMenuPage::Pause: Heading = LOCTEXT("Paused", "Paused"); break;
	case EMenuPage::Options: Heading = LOCTEXT("Options", "Options"); break;
	case EMenuPage::Controls: Heading = LOCTEXT("ControlsPage", "Controls"); break;
	case EMenuPage::Credits: Heading = LOCTEXT("Credits", "Credits"); break;
	default: Heading = LOCTEXT("Name", "SAW HIMSELF OUT"); break;
	}
	float Y = 150.f * Unit;
	if (Page == EMenuPage::Title)
	{
		DrawWords(TEXT("SAW HIMSELF OUT"), Thin, 84.f, FVector2D(Left - 4.f * Unit, 190.f * Unit), Paper, 0.f, 13.f);
		DrawWords(LOCTEXT("Place", "418 Larch Road. October 2011.").ToString(), Slanted, 28.f, FVector2D(Left, 306.f * Unit), Faint);
		Y = 450.f * Unit;
	}
	else
	{
		DrawWords(Heading.ToString(), Thin, 60.f, FVector2D(Left, Y), Paper, 0.f, Page == EMenuPage::Ending ? 9.f : 2.f);
		Y += 130.f * Unit;
		if (Page == EMenuPage::Ending)
		{
			for (const FString& Line : Wrap(EndingLine.ToString(), Slanted, 28.f, Canvas->ClipX * 0.6f))
			{
				DrawWords(Line, Slanted, 28.f, FVector2D(Left, Y - 20.f * Unit), Faint);
				Y += 40.f * Unit;
			}
			Y += 40.f * Unit;
		}
	}
	if (Page == EMenuPage::Controls)
	{
		DrawControls(Left, Y);
		Y = Canvas->ClipY - 150.f * Unit;
	}
	else if (Page == EMenuPage::Credits)
	{
		DrawCredits(Left, Y);
		Y = Canvas->ClipY - 150.f * Unit;
	}

	// The mouse only takes over when it moves, so it doesn't fight the keys.
	float MouseX = 0.f, MouseY = 0.f;
	const APlayerController* Player = GetOwningPlayerController();
	const bool bHasMouse = Player && Player->GetMousePosition(MouseX, MouseY);
	const FVector2D Mouse(MouseX, MouseY);
	const bool bMoved = bHasMouse && !Mouse.Equals(LastMouse, 0.5);
	LastMouse = bHasMouse ? Mouse : FVector2D(-1.0, -1.0);

	constexpr float Row = 54.f, Size = 33.f;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		FMenuItem& Item = Items[i];
		Item.Area = FBox2D(FVector2D(Left - 40.f * Unit, Y - 6.f * Unit), FVector2D(Left + (Item.Value ? 760.f : 520.f) * Unit, Y + (Row - 6.f) * Unit));
		if (bMoved && Item.Area.IsInside(Mouse) && Chosen != i)
		{
			Chosen = i;
			Click(TEXT("Menu_Move"));
		}
		const bool bChosen = Chosen == i;
		if (bChosen)
		{
			DrawBox(FBox2D(FVector2D(Left - 34.f * Unit, Y + 4.f * Unit), FVector2D(Left - 28.f * Unit, Y + 40.f * Unit)), Warn);
		}
		DrawWords(Item.Label.ToString(), Plain, Size, FVector2D(Left, Y), bChosen ? FLinearColor(1.f, 0.97f, 0.88f) : Faint);
		if (Item.Value)
		{
			const FString Value = bChosen ? FString::Printf(TEXT("<  %s  >"), *Item.Value().ToString()) : Item.Value().ToString();
			DrawWords(Value, Plain, Size, FVector2D(Left + 560.f * Unit, Y), bChosen ? FLinearColor(1.f, 0.97f, 0.88f) : Faint, 0.5f);
		}
		Y += Row * Unit;
	}
	const FText Help = Page == EMenuPage::Options ? LOCTEXT("OptionsHelp", "Left and right to change     Esc to go back") : LOCTEXT("MenuHelp", "Arrow keys or mouse     Enter to choose");
	if (Page != EMenuPage::Controls && Page != EMenuPage::Credits)
	{
		DrawWords(Help.ToString(), Plain, 20.f, FVector2D(Left, Canvas->ClipY - 76.f * Unit), Fade(Faint, 0.7f));
	}
	if (Page == EMenuPage::Title)
	{
		DrawWords(LOCTEXT("Headphones", "Best with headphones, in the dark.").ToString(), Slanted, 22.f, FVector2D(Canvas->ClipX - 60.f * Unit, Canvas->ClipY - 78.f * Unit), Fade(Paper, 0.6f), 1.f);
	}
}

void AChapterHUD::DrawControls(float X, float Y)
{
	const FText Rows[][2] = {
		{LOCTEXT("KeyWalk", "W A S D"), LOCTEXT("DoWalk", "Walk")},
		{LOCTEXT("KeyLook", "Mouse"), LOCTEXT("DoLook", "Look around")},
		{LOCTEXT("KeyUse", "E or left click"), LOCTEXT("DoUse", "Use what the dot is on: doors, lamps, the TV, the radio, batteries")},
		{LOCTEXT("KeyLock", "R"), LOCTEXT("DoLock", "Lock the bathroom door from inside")},
		{LOCTEXT("KeyLight", "F"), LOCTEXT("DoLight", "Flashlight. He sees it, and he feels it on his back")},
		{LOCTEXT("KeyCrouch", "Hold Ctrl or C"), LOCTEXT("DoCrouch", "Crouch: quieter, and harder to see")},
		{LOCTEXT("KeySilence", "Hold V"), LOCTEXT("DoSilence", "Silence the phone, or turn the ringer back on")},
		{LOCTEXT("KeyRead", "Hold Tab"), LOCTEXT("DoRead", "Read your messages. The screen lights your face")},
		{LOCTEXT("KeyPause", "Esc or P"), LOCTEXT("DoPause", "Pause")}};
	for (const FText (&Row)[2] : Rows)
	{
		DrawWords(Row[0].ToString(), Strong, 27.f, FVector2D(X, Y), Paper);
		DrawWords(Row[1].ToString(), Plain, 27.f, FVector2D(X + 330.f * Unit, Y), Faint);
		Y += 52.f * Unit;
	}
}

void AChapterHUD::DrawCredits(float X, float Y)
{
	const FText Rows[][2] = {
		{LOCTEXT("CreditMade", "Made with"), LOCTEXT("MadeWith", "Unreal Engine by Epic Games, and Blender")},
		{LOCTEXT("CreditModels", "Furniture and surfaces"), LOCTEXT("Models", "Poly Haven (polyhaven.com), CC0")},
		{LOCTEXT("CreditPeople", "People"), LOCTEXT("People", "Unreal's mannequin and MetaHuman head by Epic Games, aged and dressed for this game")},
		{LOCTEXT("CreditVoices", "Voices"), LOCTEXT("Voices", "Made on a PC with Qwen3-TTS by the Qwen team, Apache License 2.0. The voices are invented, and nobody real was copied. Mouths move with Unreal's MetaHuman Animator.")},
		{LOCTEXT("CreditSteps", "Footsteps"), LOCTEXT("Steps", "Recordings of wooden stairs and a wooden bridge by Gravity Sound, from Wikimedia Commons, CC BY 4.0 (creativecommons.org/licenses/by/4.0). Cut up, cleaned and filtered for this game.")},
		{LOCTEXT("CreditMusic", "Music and other sounds"), LOCTEXT("MusicBy", "Made for this game")},
		{LOCTEXT("CreditEngine", "Unreal Engine"), LOCTEXT("Epic", "This game uses Unreal\u00AE Engine. Unreal\u00AE is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal\u00AE Engine, Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.")}};
	for (const FText (&Row)[2] : Rows)
	{
		DrawWords(Row[0].ToString(), Strong, 25.f, FVector2D(X, Y), Paper);
		for (const FString& Line : Wrap(Row[1].ToString(), Plain, 25.f, Canvas->ClipX - X - 520.f * Unit))
		{
			DrawWords(Line, Plain, 25.f, FVector2D(X + 380.f * Unit, Y), Faint);
			Y += 36.f * Unit;
		}
		Y += 24.f * Unit;
	}
}

#undef LOCTEXT_NAMESPACE
