#include "Player/PhoneComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundBase.h"
#include "World/HouseSubsystem.h"

namespace
{
	constexpr float HoldNeeded = 0.6f;
	constexpr float GlowSeconds = 1.5f;
}

UPhoneComponent::UPhoneComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UPhoneComponent::PlaySound(const TCHAR* Name, float Volume, float Reach) const
{
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, Name)), GetOwner()->GetActorLocation(), Volume, Reach);
	}
}

void UPhoneComponent::Show(float Seconds)
{
	ShownUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

void UPhoneComponent::Receive(const FText& From, const FText& Text)
{
	Messages.Add({From, Text, false});
	// Long enough to read, even while running.
	Show(3.5f + Text.ToString().Len() * 0.06f);
	GlowUntil = GetWorld()->GetTimeSeconds() + GlowSeconds;
	if (bSilenced)
	{
		PlaySound(TEXT("Phone_Buzz"), 0.35f, 300.f);
		return;
	}
	PlaySound(TEXT("Phone_Ring"), 0.7f, 1500.f);
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->MakeNoise(GetOwner()->GetActorLocation(), RingNoise, GetOwner());
	}
}

void UPhoneComponent::Send(const FText& Text)
{
	Messages.Add({FText::GetEmpty(), Text, true});
	Show(4.f);
	PlaySound(TEXT("Phone_Send"), 0.4f, 300.f);
}

void UPhoneComponent::SetSilenced(bool bSilence)
{
	if (bSilenced != bSilence)
	{
		bSilenced = bSilence;
		Show(2.2f);
		OnSilenced.Broadcast();
	}
}

bool UPhoneComponent::IsGlowing() const
{
	return bReading || GetWorld()->GetTimeSeconds() < GlowUntil;
}

bool UPhoneComponent::ShowsMessages() const
{
	return bReading || GetHold() > 0.f || GetWorld()->GetTimeSeconds() < ShownUntil;
}

bool UPhoneComponent::IsShown() const
{
	return !Call.IsEmpty() || ShowsMessages();
}

void UPhoneComponent::SetHolding(bool bHold)
{
	bHolding = bHold;
	HoldSeconds = 0.f;
}

float UPhoneComponent::GetHold() const
{
	return bHolding ? FMath::Clamp(HoldSeconds / HoldNeeded, 0.f, 1.f) : 0.f;
}

void UPhoneComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bHolding)
	{
		HoldSeconds += DeltaTime;
		if (HoldSeconds >= HoldNeeded)
		{
			bHolding = false;
			PlaySound(TEXT("Menu_Pick"), 0.25f, 300.f);
			SetSilenced(!bSilenced);
		}
	}
}
