// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/StreamPlayerController.h"
#include "Interaction/InteractionComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "UI/PipHandheldWidget.h"
#include "UI/StreamScreenWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamPlayerController, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamPlayerController, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void AStreamPlayerController::BeginPlay()
{
	Super::BeginPlay();

	//화면을 한 번 누르지 않아도 처음부터 마우스로 시점을 돌림
	if (IsLocalController())
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

UStreamScreenWidget* AStreamPlayerController::OpenScreen(TSubclassOf<UStreamScreenWidget> ScreenClass)
{
	if (CurrentScreen || !ScreenClass)
	{
		return nullptr;
	}

	CurrentScreen = CreateWidget<UStreamScreenWidget>(this, ScreenClass);

	if (!CurrentScreen)
	{
		return nullptr;
	}

	//가려지는 휴대 화면의 캡처를 멈춤
	RefreshHandheld();
	CurrentScreen->AddToPlayerScreen(1);

	//키를 떼는 순간 실행하는 상호작용이 화면을 열면서 실행되지 않도록 먼저 취소
	if (AStreamPlayerCharacter* StreamCharacter = GetPawn<AStreamPlayerCharacter>())
	{
		StreamCharacter->GetInteractionComponent()->CancelHold();
		StreamCharacter->StopUsingItem();
	}

	//화면이 열린 동안에는 키를 떼는 입력이 게임에 오지 않으므로 누르던 상태를 미리 정리
	FlushPressedKeys();

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(CurrentScreen->TakeWidget());
	SetInputMode(InputMode);
	SetShowMouseCursor(true);

	DEBUG_LOG(TEXT("화면 열기: %s"), *GetNameSafe(ScreenClass));
	return CurrentScreen;
}

void AStreamPlayerController::CloseScreen()
{
	if (!CurrentScreen)
	{
		return;
	}

	DEBUG_LOG(TEXT("화면 닫기: %s"), *GetNameSafe(CurrentScreen->GetClass()));
	CurrentScreen->RemoveFromParent();
	CurrentScreen = nullptr;
	RefreshHandheld();
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void AStreamPlayerController::ToggleHandheld(TSubclassOf<UPipHandheldWidget> HandheldClass)
{
	if (CurrentScreen)
	{
		return;
	}

	if (!Handheld && HandheldClass)
	{
		Handheld = CreateWidget<UPipHandheldWidget>(this, HandheldClass);

		if (Handheld)
		{
			Handheld->AddToPlayerScreen();
		}
	}

	bHandheldOut = Handheld && !bHandheldOut;
	RefreshHandheld();
}

void AStreamPlayerController::RefreshHandheld()
{
	if (Handheld)
	{
		Handheld->SetShown(bHandheldOut && !CurrentScreen);
	}
}
