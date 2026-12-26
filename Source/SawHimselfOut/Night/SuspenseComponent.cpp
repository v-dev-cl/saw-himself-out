#include "Night/SuspenseComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/ChapterGame.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Night/VisitorCharacter.h"
#include "Player/EllenCharacter.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float FarAway = 1500.f;
	constexpr float RightHere = 220.f;
	/** Loud enough to feel, quiet enough to hear his boots over it. */
	constexpr float LayerLoudness[4] = {0.55f, 0.50f, 0.62f, 0.72f};
}

USuspenseComponent::USuspenseComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void USuspenseComponent::BeginPlay()
{
	Super::BeginPlay();
	const auto Make = [this](const TCHAR* Name)
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name));
		UAudioComponent* Audio = Sound ? UGameplayStatics::CreateSound2D(this, Sound, 1.f, 1.f, 0.f, nullptr, /*bPersistAcrossLevelTransition=*/false, /*bAutoDestroy=*/false) : nullptr;
		return Audio;
	};
	for (const TCHAR* Name : {TEXT("Music_Hunt_1"), TEXT("Music_Hunt_2"), TEXT("Music_Hunt_3"), TEXT("Music_Hunt_4")})
	{
		Layers.Add(Make(Name));
	}
	Theme = Make(TEXT("Music_Title"));
	Relief = Make(TEXT("Music_Rescue"));

	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Tape.M_Tape")))
	{
		Tape = UMaterialInstanceDynamic::Create(Look, this);
	}
	if (const TActorIterator<APostProcessVolume> It(GetWorld()); It)
	{
		Picture = *It;
	}
}

void USuspenseComponent::SetMood(EMood NewMood)
{
	Mood = NewMood;
}

void USuspenseComponent::Tear(float Seconds)
{
	TearSeconds = Seconds;
	UGameplayStatics::PlaySound2D(this, LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Tape_Tear.Tape_Tear")), 0.7f);
}

float USuspenseComponent::MeasureTension() const
{
	const AVisitorCharacter* Tom = Visitor.Get();
	const AEllenCharacter* Ellen = Cast<AEllenCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Tom || !Ellen || (Mood != EMood::Hunt && Mood != EMood::Visit))
	{
		return 0.f;
	}
	const float Distance = FVector::Dist(Ellen->GetActorLocation(), Tom->GetActorLocation());
	float Near = FMath::GetMappedRangeValueClamped(FVector2D(FarAway, RightHere), FVector2D(0.f, 1.f), Distance);
	if (Mood == EMood::Visit)
	{
		return 0.35f * Near;
	}
	Near = 0.12f + 0.68f * FMath::Pow(Near, 1.3f);
	switch (Tom->GetState())
	{
	case EVisitorState::Chasing:
	case EVisitorState::Caught:
		return 1.f;
	case EVisitorState::Turning:
		Near += 0.3f;
		break;
	case EVisitorState::AtLockedDoor:
		Near += 0.2f;
		break;
	case EVisitorState::Investigating:
		Near += 0.1f;
		break;
	default:
		break;
	}
	return FMath::Min(Near + 0.25f * Tom->GetSuspicion(), 0.9f);
}

void USuspenseComponent::UpdateMusic(float DeltaTime)
{
	const UChapterGame* Game = UChapterGame::Get(this);
	const float Loudness = Game ? Game->GetSave()->Music : 0.8f;
	const auto Play = [Loudness](UAudioComponent* Audio, float& Now, float Wanted, float Step)
	{
		if (!Audio)
		{
			return;
		}
		Now = FMath::FInterpConstantTo(Now, Wanted, Step, 1.f);
		if (Now > 0.f && !Audio->IsPlaying())
		{
			Audio->Play();
		}
		Audio->SetVolumeMultiplier(FMath::Max(Now * Loudness, 0.0001f));
		if (Now <= 0.f && Wanted <= 0.f && Audio->IsPlaying())
		{
			Audio->Stop();
		}
	};
	Play(Theme, ThemeNow, Mood == EMood::Title ? 0.75f : 0.f, DeltaTime * 0.45f);
	Play(Relief, ReliefNow, Mood == EMood::Rescue ? 0.7f : 0.f, DeltaTime * 0.3f);

	const bool bLayers = Mood == EMood::Hunt || Mood == EMood::Visit;
	const float Wanted[4] = {
		bLayers ? 0.35f + 0.65f * FMath::SmoothStep(0.f, 0.5f, Tension) : 0.f,
		bLayers ? FMath::SmoothStep(0.22f, 0.60f, Tension) : 0.f,
		bLayers ? FMath::SmoothStep(0.48f, 0.88f, Tension) : 0.f,
		bLayers ? FMath::SmoothStep(0.90f, 1.00f, Tension) : 0.f};
	const bool bStart = bLayers && Layers.Num() == 4 && Layers[0] && !Layers[0]->IsPlaying();
	for (int32 i = 0; i < Layers.Num(); ++i)
	{
		if (!Layers[i])
		{
			continue;
		}
		if (bStart)
		{
			// All four in the same frame, or the drum would drift away from the strings.
			Layers[i]->Play();
		}
		LayerNow[i] = FMath::FInterpConstantTo(LayerNow[i], Wanted[i], DeltaTime, Wanted[i] > LayerNow[i] ? 1.1f : 0.32f);
		Layers[i]->SetVolumeMultiplier(FMath::Max(LayerNow[i] * LayerLoudness[i] * Loudness, 0.0001f));
	}
	if (!bLayers && LayerNow[0] + LayerNow[1] + LayerNow[2] + LayerNow[3] <= 0.f)
	{
		for (UAudioComponent* Layer : Layers)
		{
			if (Layer && Layer->IsPlaying())
			{
				Layer->Stop();
			}
		}
	}
}

void USuspenseComponent::UpdateTape(float DeltaTime)
{
	if (!Tape || !Picture.IsValid())
	{
		return;
	}
	TearSeconds = FMath::Max(0.f, TearSeconds - DeltaTime);
	const UChapterGame* Game = UChapterGame::Get(this);
	const bool bWanted = !Game || Game->GetSave()->bTapeEffect;
	TapeNow = FMath::FInterpTo(TapeNow, FMath::Max(TapeBase, 0.85f * FMath::SmoothStep(0.25f, 1.f, Tension)), DeltaTime, 2.5f);
	Tape->SetScalarParameterValue(TEXT("Amount"), TapeNow);
	Tape->SetScalarParameterValue(TEXT("Tear"), FMath::Min(TearSeconds * 3.f, 1.f));
	Picture->AddOrUpdateBlendable(Tape.Get(), bWanted || TearSeconds > 0.f ? 1.f : 0.f);
}

void USuspenseComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// It creeps up on her, and takes a long time to let go.
	const float Wanted = MeasureTension();
	Tension = FMath::FInterpConstantTo(Tension, Wanted, DeltaTime, Wanted >= 1.f ? 3.f : Wanted > Tension ? 0.5f : 0.13f);
	UpdateMusic(DeltaTime);
	UpdateTape(DeltaTime);
}
