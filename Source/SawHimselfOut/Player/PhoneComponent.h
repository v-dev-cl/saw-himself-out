#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PhoneComponent.generated.h"

USTRUCT()
struct FPhoneMessage
{
	GENERATED_BODY()

	FText From;
	FText Text;
	bool bMine = false;
};

/** Ellen's phone. Every message lights it up and rings, unless she has silenced it. */
UCLASS()
class SAWHIMSELFOUT_API UPhoneComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPhoneComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Receive(const FText& From, const FText& Text);
	void Send(const FText& Text);

	UFUNCTION(BlueprintCallable, Category = "Phone")
	void SetSilenced(bool bSilence);

	UFUNCTION(BlueprintPure, Category = "Phone")
	bool IsSilenced() const { return bSilenced; }

	/** Bright enough to give her away. */
	bool IsGlowing() const;

	/** On screen, because something came in or she is reading it. */
	bool IsShown() const;

	/** Not only a call: there is something to read. */
	bool ShowsMessages() const;

	/** The silence key is down. */
	void SetHolding(bool bHold);
	void SetReading(bool bRead) { bReading = bRead && !Messages.IsEmpty(); }

	/** How far she has held the key, from 0 to 1. */
	float GetHold() const;

	const TArray<FPhoneMessage>& GetMessages() const { return Messages; }

	/** A line across the top of the screen, such as "Calling 911". Empty for none. */
	FText Call;

	FSimpleMulticastDelegate OnSilenced;

	/** How far away a ring can be heard, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phone")
	float RingNoise = 2600.f;

private:
	void Show(float Seconds);
	void PlaySound(const TCHAR* Name, float Volume, float Reach) const;

	TArray<FPhoneMessage> Messages;
	double ShownUntil = -1.0;
	double GlowUntil = -1.0;
	float HoldSeconds = 0.f;
	bool bHolding = false;
	bool bReading = false;
	bool bSilenced = false;
};
