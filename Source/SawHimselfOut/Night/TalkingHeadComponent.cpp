#include "Night/TalkingHeadComponent.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogTalk, Log, All);

UTalkingHeadComponent::UTalkingHeadComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool UTalkingHeadComponent::Learn(const FString& Name)
{
	FString Text;
	TSharedPtr<FJsonObject> File;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Speech") / Name + TEXT(".talk.json");
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), File) || !File)
	{
		UE_LOG(LogTalk, Warning, TEXT("%s can't talk: there is no %s"), *Name, *Path);
		return false;
	}
	Rate = File->GetNumberField(TEXT("rate"));
	Shapes.Reset();
	for (int32 i = 0; i < File->GetIntegerField(TEXT("shapes")); ++i)
	{
		Shapes.Add(*FString::Printf(TEXT("Talk_%02d"), i));
	}
	Shown.Init(0.f, Shapes.Num());
	Saying = Idle = nullptr;
	Lines.Reset();
	for (const auto& Line : File->GetObjectField(TEXT("lines"))->Values)
	{
		FMoves& Moves = Lines.Add(FString(Line.Key));
		for (const TSharedPtr<FJsonValue>& Frame : Line.Value->AsArray())
		{
			for (const TSharedPtr<FJsonValue>& Weight : Frame->AsArray())
			{
				Moves.Weights.Add(Weight->AsNumber());
			}
			++Moves.Frames;
		}
	}
	Idle = Lines.Find(TEXT("idle"));
	IdleFor = FMath::FRandRange(0.f, 5.f);
	return true;
}

bool UTalkingHeadComponent::Say(const FString& Line)
{
	Saying = Lines.Find(Line);
	SaidFor = 0.f;
	return Saying != nullptr;
}

void UTalkingHeadComponent::Sample(const FMoves& Moves, float Time, TArray<float>& Out) const
{
	const int32 Count = Shapes.Num();
	const float At = FMath::Clamp(Time * Rate, 0.f, Moves.Frames - 1.f);
	const int32 Before = FMath::FloorToInt32(At), After = FMath::Min(Before + 1, Moves.Frames - 1);
	Out.SetNumUninitialized(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Out[i] = FMath::Lerp(Moves.Weights[Before * Count + i], Moves.Weights[After * Count + i], At - Before);
	}
}

void UTalkingHeadComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// Before the pose, so that it shows in the same frame.
	if (!Shapes.IsEmpty() && IsVisible())
	{
		MoveMouth(DeltaTime);
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UTalkingHeadComponent::MoveMouth(float DeltaTime)
{
	TArray<float> Wanted;
	if (Saying)
	{
		SaidFor += DeltaTime;
		Sample(*Saying, SaidFor, Wanted);
		if (SaidFor * Rate >= Saying->Frames)
		{
			Saying = nullptr;
		}
	}
	else if (Idle)
	{
		IdleFor = FMath::Fmod(IdleFor + DeltaTime, Idle->Frames / Rate);
		Sample(*Idle, IdleFor, Wanted);
	}
	else
	{
		Wanted.Init(0.f, Shapes.Num());
	}
	// In step with the sound while he talks, and without a jump from one thing to the next.
	const float Blend = Saying ? FMath::Clamp(SaidFor / 0.12f, 0.f, 1.f) : 1.f - FMath::Exp(-DeltaTime * 14.f);
	for (int32 i = 0; i < Shapes.Num(); ++i)
	{
		Shown[i] = FMath::Lerp(Shown[i], Wanted[i], Blend);
		SetMorphTarget(Shapes[i], Shown[i]);
	}
}
