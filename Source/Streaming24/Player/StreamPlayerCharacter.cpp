// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/StreamPlayerCharacter.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Data/StreamTuningData.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamCarryableItem.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerController.h"
#include "Settings/StreamGameUserSettings.h"
#include "Sleep/SleepSubsystem.h"
#include "UI/DrowsinessWidget.h"
#include "UI/PipHandheldWidget.h"
#include "UI/SleepScreenWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamPlayerCharacter, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamPlayerCharacter, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

AStreamPlayerCharacter::AStreamPlayerCharacter()
{
	//줌 배율이 바뀌는 동안에만 틱을 켬
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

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

void AStreamPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	UStreamGameUserSettings::Get()->OnFieldOfViewChanged.AddUObject(this, &AStreamPlayerCharacter::UpdateFieldOfView);
	UpdateFieldOfView();

	if (USleepSubsystem* Sleep = GetWorld()->GetSubsystem<USleepSubsystem>())
	{
		Sleep->OnSleepStarted.AddUObject(this, &AStreamPlayerCharacter::HandleSleepStarted);
		Sleep->OnReportReady.AddUObject(this, &AStreamPlayerCharacter::HandleSleepReportReady);
		Sleep->OnSleepEnded.AddUObject(this, &AStreamPlayerCharacter::HandleSleepEnded);
	}
}

void AStreamPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController && PlayerController->IsLocalController() && DrowsinessClass && !Drowsiness)
	{
		Drowsiness = CreateWidget<UDrowsinessWidget>(PlayerController, DrowsinessClass);

		if (Drowsiness)
		{
			//휴대 화면과 열린 화면은 흐려지지 않도록 가장 뒤에 둠
			Drowsiness->AddToPlayerScreen(-1);
		}
	}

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
		EnhancedInput->BindAction(TogglePipAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::TogglePip);
	}

	if (PipClipAction)
	{
		EnhancedInput->BindAction(PipClipAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::SavePipClip);
	}

	if (PipChannelAction)
	{
		EnhancedInput->BindAction(PipChannelAction, ETriggerEvent::Triggered, this, &AStreamPlayerCharacter::HandleWheel);
	}

	if (PipSelectAction)
	{
		EnhancedInput->BindAction(PipSelectAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::SelectPipView);
	}

	if (TurnOverAction)
	{
		EnhancedInput->BindAction(TurnOverAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::TurnOverItem);
	}

	if (UseItemAction)
	{
		EnhancedInput->BindAction(UseItemAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::ToggleUseItem);
	}

	if (ApplyItemAction)
	{
		EnhancedInput->BindAction(ApplyItemAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::ApplyItemPressed);
		EnhancedInput->BindAction(ApplyItemAction, ETriggerEvent::Completed, this, &AStreamPlayerCharacter::ApplyItemReleased);
		EnhancedInput->BindAction(ApplyItemAction, ETriggerEvent::Canceled, this, &AStreamPlayerCharacter::ApplyItemReleased);
	}

	if (PauseAction)
	{
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AStreamPlayerCharacter::OpenPauseMenu);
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
	//당겨 볼수록 화면이 크게 움직이므로 배율만큼 느리게 회전
	const FVector2D Input = Value.Get<FVector2D>() * UStreamGameUserSettings::Get()->GetMouseSensitivity() / CurrentZoom;

	if (AStreamCarryableItem* Item = UsedItem.Get())
	{
		//시점 입력의 Y는 아래쪽이 양수
		Item->MoveUse(FVector2D(Input.X, -Input.Y));
		return;
	}

	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
}

void AStreamPlayerCharacter::TurnOverItem()
{
	if (AStreamCarryableItem* Item = CarryComponent->GetCarriedItem())
	{
		const bool bWasUsing = IsUsingItem();
		const bool bWasApplying = bApplyHeld;
		StopUsingItem();
		Item->TurnOver();

		//닦던 중이면 뒤집은 면을 이어서 닦음
		if (bWasUsing)
		{
			StartUsingItem();

			//버튼을 누른 채 뒤집으면 눌림 이벤트가 다시 오지 않으므로 직접 이어 줌
			if (bWasApplying)
			{
				ApplyItemPressed();
			}
		}
	}
}

void AStreamPlayerCharacter::ToggleUseItem()
{
	if (IsUsingItem())
	{
		StopUsingItem();
	}
	else
	{
		StartUsingItem();
	}
}

void AStreamPlayerCharacter::ApplyItemPressed()
{
	if (AStreamCarryableItem* Item = UsedItem.Get())
	{
		bApplyHeld = true;
		Item->SetUsePressed(true);
	}
}

void AStreamPlayerCharacter::ApplyItemReleased()
{
	bApplyHeld = false;

	if (AStreamCarryableItem* Item = UsedItem.Get())
	{
		Item->SetUsePressed(false);
	}
}

void AStreamPlayerCharacter::StartUsingItem()
{
	AStreamCarryableItem* Item = CarryComponent->GetCarriedItem();

	if (Item && !IsUsingItem() && Item->BeginUse())
	{
		UsedItem = Item;
		Item->OnUseFinished.BindUObject(this, &AStreamPlayerCharacter::StopUsingItem);
		InteractionComponent->CancelHold();
	}
}

void AStreamPlayerCharacter::StopUsingItem()
{
	if (AStreamCarryableItem* Item = UsedItem.Get())
	{
		Item->EndUse();
	}

	UsedItem.Reset();
	bApplyHeld = false;
}

void AStreamPlayerCharacter::OpenPauseMenu()
{
	if (AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>())
	{
		PlayerController->OpenPauseMenu();
	}
}

void AStreamPlayerCharacter::InteractPressed()
{
	//쓰는 상태에서는 상호작용 문구가 보이지 않으므로 실행하지도 않음
	if (IsUsingItem())
	{
		return;
	}

	InteractionComponent->BeginInteract();
}

void AStreamPlayerCharacter::InteractReleased()
{
	InteractionComponent->EndInteract();
}

void AStreamPlayerCharacter::TogglePip()
{
	if (AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>())
	{
		if (!PipHandheldClass)
		{
			DEBUG_LOG(TEXT("PipHandheldClass가 지정되지 않음: %s"), *GetNameSafe(GetClass()));
		}

		PlayerController->ToggleHandheld(PipHandheldClass);

		//휴대 화면을 꺼낸 동안에는 휠이 채널을 바꾸므로 당겨 둔 시야를 되돌림
		if (GetHandheld())
		{
			SetTargetZoom(1.f);
		}
	}
}

void AStreamPlayerCharacter::SavePipClip()
{
	if (UPipHandheldWidget* Handheld = GetHandheld())
	{
		Handheld->SaveClips();
	}
}

void AStreamPlayerCharacter::HandleWheel(const FInputActionValue& Value)
{
	const float Amount = Value.Get<float>();

	if (FMath::IsNearlyZero(Amount))
	{
		return;
	}

	if (UPipHandheldWidget* Handheld = GetHandheld())
	{
		Handheld->StepChannel(Amount > 0.f ? 1 : -1);
		return;
	}

	//한 칸보다 작거나 한 프레임에 여러 칸인 입력도 돌린 만큼 반영
	SetTargetZoom(TargetZoom * FMath::Pow(ZoomStep, Amount));
}

void AStreamPlayerCharacter::SetTargetZoom(float Zoom)
{
	TargetZoom = FMath::Clamp(Zoom, 1.f, FMath::Max(MaxZoom, 1.f));
	SetActorTickEnabled(!FMath::IsNearlyEqual(CurrentZoom, TargetZoom));
}

void AStreamPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	CurrentZoom = FMath::FInterpTo(CurrentZoom, TargetZoom, DeltaSeconds, ZoomInterpSpeed);

	if (FMath::IsNearlyEqual(CurrentZoom, TargetZoom, 0.001f))
	{
		CurrentZoom = TargetZoom;
		SetActorTickEnabled(false);
	}

	UpdateFieldOfView();
}

void AStreamPlayerCharacter::UpdateFieldOfView()
{
	//화면에 보이는 크기가 배율과 비례하도록 시야각의 탄젠트를 나눔
	const float BaseHalfAngle = FMath::DegreesToRadians(UStreamGameUserSettings::Get()->GetFieldOfView() * 0.5f);
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(BaseHalfAngle) / CurrentZoom)));
}

void AStreamPlayerCharacter::SelectPipView()
{
	if (UPipHandheldWidget* Handheld = GetHandheld())
	{
		Handheld->SelectNextView();
	}
}

UPipHandheldWidget* AStreamPlayerCharacter::GetHandheld() const
{
	const AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>();
	return PlayerController ? PlayerController->GetHandheld() : nullptr;
}

void AStreamPlayerCharacter::HandleSleepStarted()
{
	AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>();

	if (!PlayerController)
	{
		return;
	}

	StopUsingItem();
	InteractionComponent->CancelHold();

	//PC를 쓰다가 상한을 넘기면 PC 화면을 닫고 잠듦
	PlayerController->CloseScreen();
	SleepScreen = PlayerController->OpenScreen(SleepScreenClass);
	//화면이 열리지 않아도 자는 동안에는 조작할 수 없게 함
	DisableInput(PlayerController);
	FadeView(0.f, 1.f, GetWorld()->GetSubsystem<UGameClockSubsystem>()->GetTuning().FallAsleepSeconds);
}

void AStreamPlayerCharacter::HandleSleepReportReady()
{
	//리포트를 보여 줄 화면이 없으면 닫을 수도 없으므로 바로 일어남
	if (!SleepScreen)
	{
		DEBUG_LOG(TEXT("수면 화면을 열지 못해 리포트를 건너뜀: %s"), *GetNameSafe(GetClass()));
		GetWorld()->GetSubsystem<USleepSubsystem>()->DismissReport();
	}
}

void AStreamPlayerCharacter::HandleSleepEnded()
{
	if (AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>())
	{
		PlayerController->CloseScreen();
		EnableInput(PlayerController);
	}

	SleepScreen = nullptr;
	FadeView(1.f, 0.f, GetWorld()->GetSubsystem<UGameClockSubsystem>()->GetTuning().WakeFadeSeconds);

	//자는 동안 집을 잃었으면 리포트를 닫은 뒤에 알림
	if (AStreamPlayerController* PlayerController = GetController<AStreamPlayerController>())
	{
		PlayerController->ShowGameOver();
	}
}

void AStreamPlayerCharacter::FadeView(float FromAlpha, float ToAlpha, float Seconds) const
{
	const APlayerController* PlayerController = GetController<APlayerController>();

	if (PlayerController && PlayerController->PlayerCameraManager)
	{
		//어두워진 뒤에는 다시 밝힐 때까지 유지
		PlayerController->PlayerCameraManager->StartCameraFade(FromAlpha, ToAlpha, Seconds, FLinearColor::Black, false, ToAlpha > 0.f);
	}
}

void AStreamPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UStreamGameUserSettings::Get()->OnFieldOfViewChanged.RemoveAll(this);

	if (USleepSubsystem* Sleep = GetWorld()->GetSubsystem<USleepSubsystem>())
	{
		Sleep->OnSleepStarted.RemoveAll(this);
		Sleep->OnReportReady.RemoveAll(this);
		Sleep->OnSleepEnded.RemoveAll(this);
	}

	if (Drowsiness)
	{
		Drowsiness->RemoveFromParent();
		Drowsiness = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}
