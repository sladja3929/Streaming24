// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/StreamPlayerController.h"
#include "Interaction/InteractionComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "UI/StreamScreenWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamPlayerController, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamPlayerController, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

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

	CurrentScreen->AddToPlayerScreen();

	//화면이 열린 동안에는 키를 떼는 입력이 게임에 오지 않으므로 누르던 상태를 미리 정리
	FlushPressedKeys();

	if (const AStreamPlayerCharacter* StreamCharacter = GetPawn<AStreamPlayerCharacter>())
	{
		StreamCharacter->GetInteractionComponent()->EndInteract();
	}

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
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}
