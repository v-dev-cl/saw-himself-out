#include "Player/EllenCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Materials/MaterialInterface.h"
#include "Game/ChapterGame.h"
#include "Interaction/InteractionComponent.h"
#include "Player/PhoneComponent.h"
#include "Sound/SoundBase.h"
#include "UI/ChapterHUD.h"
#include "UObject/ConstructorHelpers.h"
#include "World/HouseSubsystem.h"

#define LOCTEXT_NAMESPACE "Ellen"

namespace
{
	constexpr float FlashlightCandelas = 95.f;
	constexpr float LowBattery = 0.25f; // It starts to dim and flicker here.
	constexpr float BoardNoise = 750.f; // The loud floorboard in the hall, however carefully she steps on it.
}

AEllenCharacter::AEllenCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// 168 cm tall with eyes at 158 cm, and slim enough for an 80 cm closet door.
	GetCapsuleComponent()->InitCapsuleSize(28.f, 84.f);
	BaseEyeHeight = 74.f;
	CrouchedEyeHeight = 32.f;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = 230.f;
	Movement->MaxWalkSpeedCrouched = 110.f;
	Movement->BrakingDecelerationWalking = 1200.f;
	Movement->MaxStepHeight = 30.f;
	Movement->SetCrouchedHalfHeight(50.f);
	Movement->GetNavAgentPropertiesRef().bCanCrouch = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(80.f);

	PhoneLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PhoneLight"));
	PhoneLight->SetupAttachment(Camera);
	PhoneLight->SetRelativeLocation(FVector(26.f, 16.f, -20.f));
	PhoneLight->SetIntensityUnits(ELightUnits::Candelas);
	PhoneLight->SetIntensity(0.22f);
	PhoneLight->SetAttenuationRadius(380.f);
	PhoneLight->SetSourceRadius(5.f);
	PhoneLight->SetSpecularScale(0.3f);
	PhoneLight->SetLightColor(FLinearColor(0.50f, 0.72f, 1.f));
	PhoneLight->SetCastShadows(false);
	PhoneLight->SetVisibility(false);

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(Camera);
	Flashlight->SetRelativeLocation(FVector(10.f, 14.f, -16.f));
	Flashlight->SetIntensityUnits(ELightUnits::Candelas);
	Flashlight->SetIntensity(FlashlightCandelas);
	Flashlight->SetInnerConeAngle(24.f);
	Flashlight->SetOuterConeAngle(28.f);
	Flashlight->SetSourceRadius(1.5f);
	Flashlight->SetVolumetricScatteringIntensity(0.12f);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Beam(TEXT("/Game/Materials/M_FlashlightBeam.M_FlashlightBeam"));
	Flashlight->SetLightFunctionMaterial(Beam.Object);
	Flashlight->SetAttenuationRadius(2500.f);
	Flashlight->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f));
	Flashlight->SetVisibility(false);

	Interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));
	Phone = CreateDefaultSubobject<UPhoneComponent>(TEXT("Phone"));
}

void AEllenCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateCamera(DeltaSeconds);
	UpdateFlashlight(DeltaSeconds);
	PhoneLight->SetVisibility(Phone->IsGlowing());
	UpdateFootsteps();
}

void AEllenCharacter::UpdateCamera(float DeltaSeconds)
{
	// Crouching moves the capsule in one step. The camera follows smoothly.
	EyeHeightNow = FMath::FInterpTo(EyeHeightNow, BaseEyeHeight, DeltaSeconds, 10.f);

	// A head that is being carried by someone, not a camera on rails: it dips with each step, and breathes.
	const float Speed = GetCharacterMovement()->IsMovingOnGround() ? GetVelocity().Size2D() : 0.f;
	StepPhase = FMath::Fmod(StepPhase + Speed * DeltaSeconds / 72.f * UE_PI, UE_TWO_PI);
	StepStrength = FMath::FInterpTo(StepStrength, FMath::Min(Speed / 200.f, 1.f), DeltaSeconds, 6.f);
	const float Breath = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.4f) * 0.35f;
	Camera->SetRelativeLocation(FVector(0.f, FMath::Sin(StepPhase) * 0.9f * StepStrength, EyeHeightNow - FMath::Abs(FMath::Cos(StepPhase)) * 1.6f * StepStrength + Breath));
	LyingAmount = FMath::FInterpConstantTo(LyingAmount, bLying ? 1.f : 0.f, DeltaSeconds, 0.9f);
	if (LyingAmount > 0.f)
	{
		Camera->SetWorldLocation(FMath::Lerp(Camera->GetComponentLocation(), LyingHead + FVector(0.f, 0.f, Breath * 2.f), FMath::SmoothStep(0.f, 1.f, LyingAmount)));
	}
}

void AEllenCharacter::LieDown(const FVector& Head)
{
	LyingHead = Head;
	bLying = true;
	LyingAmount = 1.f;
}

void AEllenCharacter::GetUp()
{
	if (bLying)
	{
		bLying = false;
		if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
		{
			House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Lie_Down.Lie_Down")), GetActorLocation(), 0.35f, 500.f);
		}
	}
}

void AEllenCharacter::UpdateFlashlight(float DeltaSeconds)
{
	// The hand arrives a little after the eyes.
	const FRotator View = GetControlRotation();
	const float Time = GetWorld()->GetTimeSeconds();
	const FRotator Unsteady(FMath::Sin(Time * 1.3f) * 0.4f + FMath::Cos(StepPhase * 2.f) * 0.5f * StepStrength, FMath::Sin(Time * 0.9f) * 0.5f + FMath::Sin(StepPhase) * 0.7f * StepStrength, 0.f);
	FlashlightAim = FMath::RInterpTo(FlashlightAim, View, DeltaSeconds, 13.f);
	Flashlight->SetWorldRotation(FlashlightAim + Unsteady);

	if (!IsFlashlightOn())
	{
		return;
	}
	Battery = FMath::Max(0.f, Battery - DeltaSeconds / BatterySeconds);
	if (Battery <= 0.f)
	{
		SetFlashlight(false);
		AChapterHUD::ShowThought(this, LOCTEXT("Died", "No. No, no, not now."));
		return;
	}
	float Strength = FMath::GetMappedRangeValueClamped(FVector2D(0.f, LowBattery), FVector2D(0.22f, 1.f), Battery);
	if (Battery < LowBattery)
	{
		// Bad contact: mostly fine, then it drops out for a moment.
		const float Contact = FMath::PerlinNoise1D(Time * 7.f) + 0.5f * FMath::PerlinNoise1D(Time * 23.f);
		Strength *= Contact > 0.45f - 0.35f * (1.f - Battery / LowBattery) ? 0.25f : 1.f;
	}
	// Eyes get used to a bright spot and to the dark. The camera doesn't, so change the light a little instead.
	const FVector Hand = Flashlight->GetComponentLocation();
	FHitResult Hit;
	FCollisionQueryParams Query(NAME_None, false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Hand, Hand + Flashlight->GetForwardVector() * 1200.f, ECC_Pawn, Query);
	Glare = FMath::FInterpTo(Glare, FMath::Clamp((bHit ? Hit.Distance : 1200.f) / 450.f, 0.16f, 2.6f), DeltaSeconds, 5.f);
	Flashlight->SetIntensity(FlashlightCandelas * Strength * Glare);
}

void AEllenCharacter::AddBattery(float Amount)
{
	Battery = FMath::Clamp(Battery + Amount, 0.f, 1.f);
}

void AEllenCharacter::UpdateFootsteps()
{
	const FVector Here = GetActorLocation();
	const float Stride = IsCrouched() ? 55.f : 72.f;
	if (!GetCharacterMovement()->IsMovingOnGround() || GetVelocity().Size2D() < 20.f || FVector::DistSquared2D(Here, LastStep) < FMath::Square(Stride))
	{
		return;
	}
	LastStep = Here;
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		const FVector Feet = Here - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const bool bLoudBoard = House->PlayStep(TEXT("Ellen"), Feet, IsCrouched() ? 0.13f : 0.5f, 800.f, this);
		House->MakeNoise(Feet, bLoudBoard ? BoardNoise : IsCrouched() ? CrouchNoise : WalkNoise, this);
	}
}

bool AEllenCharacter::IsLit() const
{
	const UHouseSubsystem* House = UHouseSubsystem::Get(this);
	return IsFlashlightOn() || Phone->IsGlowing() || (House && House->IsLitByLamp(GetActorLocation() + FVector(0.f, 0.f, 20.f), this));
}

void AEllenCharacter::SetFlashlight(bool bOn)
{
	Flashlight->SetVisibility(bOn && Battery > 0.f);
}

FVector AEllenCharacter::GetBeamStart() const
{
	return Flashlight->GetComponentLocation();
}

FVector AEllenCharacter::GetBeamDirection() const
{
	return Flashlight->GetForwardVector();
}

void AEllenCharacter::SetCarrying(bool bCarry)
{
	bCarrying = bCarry;
	GetCharacterMovement()->MaxWalkSpeed = bCarry ? 165.f : 230.f;
}

bool AEllenCharacter::IsFlashlightOn() const
{
	return Flashlight->IsVisible();
}

void AEllenCharacter::CreateInputActions()
{
	const auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	InteractAction = MakeAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
	SecondaryAction = MakeAction(TEXT("IA_InteractSecondary"), EInputActionValueType::Boolean);
	FlashlightAction = MakeAction(TEXT("IA_Flashlight"), EInputActionValueType::Boolean);
	CrouchAction = MakeAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	SilenceAction = MakeAction(TEXT("IA_SilencePhone"), EInputActionValueType::Boolean);
	ReadAction = MakeAction(TEXT("IA_ReadPhone"), EInputActionValueType::Boolean);

	Controls = NewObject<UInputMappingContext>(this, TEXT("IMC_Controls"));

	// Move is X = right, Y = forward. A key gives X, so forward and back are swizzled onto Y.
	const auto MapMove = [this](const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapping = Controls->MapKey(MoveAction, Key);
		if (bNegative)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Controls));
		}
		if (bForwardAxis)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Controls));
		}
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);

	Controls->MapKey(LookAction, EKeys::Mouse2D);
	Controls->MapKey(InteractAction, EKeys::E);
	Controls->MapKey(InteractAction, EKeys::LeftMouseButton);
	Controls->MapKey(SecondaryAction, EKeys::R);
	Controls->MapKey(FlashlightAction, EKeys::F);
	Controls->MapKey(CrouchAction, EKeys::LeftControl);
	Controls->MapKey(CrouchAction, EKeys::C);
	Controls->MapKey(SilenceAction, EKeys::V);
	Controls->MapKey(ReadAction, EKeys::Tab);
	Controls->MapKey(ReadAction, EKeys::T);
}

void AEllenCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!Controls)
	{
		CreateInputActions();
	}

	const APlayerController* Player = GetController<APlayerController>();
	if (const ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Input->AddMappingContext(Controls, 0);
		}
	}

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AEllenCharacter::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AEllenCharacter::OnLook);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AEllenCharacter::OnInteract);
	Input->BindAction(SecondaryAction, ETriggerEvent::Started, this, &AEllenCharacter::OnInteractSecondary);
	Input->BindAction(FlashlightAction, ETriggerEvent::Started, this, &AEllenCharacter::OnToggleFlashlight);
	Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &AEllenCharacter::OnCrouchPressed);
	Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AEllenCharacter::OnCrouchReleased);
	Input->BindAction(SilenceAction, ETriggerEvent::Started, this, &AEllenCharacter::OnPhonePressed);
	Input->BindAction(SilenceAction, ETriggerEvent::Completed, this, &AEllenCharacter::OnPhoneReleased);
	Input->BindAction(ReadAction, ETriggerEvent::Started, this, &AEllenCharacter::OnReadPressed);
	Input->BindAction(ReadAction, ETriggerEvent::Completed, this, &AEllenCharacter::OnReadReleased);
}

void AEllenCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Direction = Value.Get<FVector2D>();
	if (LyingAmount > 0.f)
	{
		GetUp();
		return;
	}
	AddMovementInput(GetActorForwardVector(), Direction.Y);
	AddMovementInput(GetActorRightVector(), Direction.X);
}

void AEllenCharacter::OnLook(const FInputActionValue& Value)
{
	const UChapterGame* Game = UChapterGame::Get(this);
	const UChapterSave* Options = Game ? Game->GetSave() : nullptr;
	const FVector2D Delta = Value.Get<FVector2D>() * LookSensitivity * (Options ? Options->MouseSpeed : 1.f);
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(Options && Options->bInvertMouse ? Delta.Y : -Delta.Y);
}

void AEllenCharacter::OnInteract()
{
	Interaction->TryInteract();
}

void AEllenCharacter::OnInteractSecondary()
{
	Interaction->TryInteractSecondary();
}

void AEllenCharacter::OnToggleFlashlight()
{
	if (UHouseSubsystem* House = UHouseSubsystem::Get(this))
	{
		House->PlaySoundAt(LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Switch.Switch")), Flashlight->GetComponentLocation(), 0.3f, 400.f, 1.25f);
	}
	if (!bHasFlashlight)
	{
		AChapterHUD::ShowThought(this, LOCTEXT("1.35", "The flashlight's in Dad's drawers."));
		return;
	}
	if (bCarrying)
	{
		AChapterHUD::ShowThought(this, LOCTEXT("HandsFull", "Not with my arms full."));
		return;
	}
	if (Battery <= 0.f)
	{
		AChapterHUD::ShowThought(this, LOCTEXT("Dead", "Dead. Dad kept spare batteries everywhere."));
		return;
	}
	SetFlashlight(!IsFlashlightOn());
}

void AEllenCharacter::OnCrouchPressed()
{
	Crouch();
}

void AEllenCharacter::OnCrouchReleased()
{
	UnCrouch();
}

void AEllenCharacter::OnPhonePressed()
{
	Phone->SetHolding(true);
}

void AEllenCharacter::OnPhoneReleased()
{
	Phone->SetHolding(false);
}

void AEllenCharacter::OnReadPressed()
{
	Phone->SetReading(true);
}

void AEllenCharacter::OnReadReleased()
{
	Phone->SetReading(false);
}

#undef LOCTEXT_NAMESPACE
