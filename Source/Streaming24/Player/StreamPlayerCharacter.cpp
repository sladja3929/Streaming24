// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/StreamPlayerCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Interaction/InteractionComponent.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerController.h"
#include "UI/PipScreenWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamPlayerCharacter, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamPlayerCharacter, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

AStreamPlayerCharacter::AStreamPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	//실내 문(폭 82cm)을 여유 있게 지나는 크기
	GetCapsuleComponent()->InitCapsuleSize(28.f, 88.f);
	GetCharacterMovement()->MaxWalkSpeed = 300.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 1500.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	//바닥에서 눈높이 160cm
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Camera->bUsePawnControlRotation = true;

	CarryAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("CarryAnchor"));
	CarryAnchor->SetupAttachment(Camera);
	CarryAnchor->SetRelativeLocation(FVector(60.f, 22.f, -24.f));

	InteractionComponent = CreateDefaultSubobject<UInteractionComponent>(TEXT("InteractionComponent"));
	CarryComponent = CreateDefaultSubobject<UCarryComponent>(TEXT("CarryComponent"));
}

void AStreamPlayerCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	CarryComponent->SetCarryAnchor(CarryAnchor);
}

void AStreamPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	const APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (!PlayerController || !DefaultMappingContext)
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void AStreamPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);

	if (!EnhancedInput || !DefaultMappingContext || !MoveAction || !LookAction || !InteractAction)
	{
		DEBUG_LOG(TEXT("입력 에셋이 지정되지 않음: %s"), *GetNameSafe(GetClass()));
		return;
	}

	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AStreamPlayerCharacter::Move);
	EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &AStreamPlayerCharacter::Look);
	EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::InteractPressed);
	EnhancedInput->BindAction(InteractAction, ETriggerEvent::Completed, this, &AStreamPlayerCharacter::InteractReleased);
	EnhancedInput->BindAction(InteractAction, ETriggerEvent::Canceled, this, &AStreamPlayerCharacter::InteractReleased);

	if (TogglePipAction)
	{
		EnhancedInput->BindAction(TogglePipAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::OpenPip);
	}
}

FVector AStreamPlayerCharacter::GetPawnViewLocation() const
{
	return Camera->GetComponentLocation();
}

void AStreamPlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);

	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Input.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Input.X);
}

void AStreamPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();

	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
}

void AStreamPlayerCharacter::InteractPressed()
{
	//바라보는 대상이 없을 때만 들고 있는 물체를 내려놓음
	if (!InteractionComponent->BeginInteract())
	{
		CarryComponent->PutDown();
	}
}

void AStreamPlayerCharacter::InteractReleased()
{
	InteractionComponent->EndInteract();
}

void AStreamPlayerCharacter::OpenPip()
{
	AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>();

	if (!PlayerController)
	{
		return;
	}

	if (!PipScreenClass)
	{
		DEBUG_LOG(TEXT("PipScreenClass가 지정되지 않음: %s"), *GetNameSafe(GetClass()));
		return;
	}

	UStreamScreenWidget* Screen = PlayerController->OpenScreen(PipScreenClass);
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer());

	//화면이 입력을 가져가므로 닫을 때는 화면이 같은 키를 직접 받음
	if (Screen && Subsystem)
	{
		Screen->AddCloseKeys(Subsystem->QueryKeysMappedToAction(TogglePipAction));
	}
}
