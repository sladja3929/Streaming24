// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/StreamPlayerController.h"
#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Clock/GameClockSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamAction.h"
#include "Mission/MissionSubsystem.h"
#include "Player/StreamPlayerCharacter.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Progress/StreamSessionSubsystem.h"
#include "Settings/StreamGameUserSettings.h"
#include "Sleep/SleepSubsystem.h"
#include "UI/PipHandheldWidget.h"
#include "UI/StreamScreenWidget.h"
#include "UI/Theme/StreamUITheme.h"
#include "UnrealClient.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamPlayerController, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamPlayerController, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//타이틀 배경을 찍는 카메라 액터의 태그
	const FName TitleCameraTag(TEXT("TitleCamera"));
}

void AStreamPlayerController::BeginPlay()
{
	Super::BeginPlay();

	//화면을 한 번 누르지 않아도 처음부터 마우스로 시점을 돌림
	if (IsLocalController())
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
		UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
		Settings->ApplyMasterVolume(*GetWorld());

		//레벨보다 먼저 만들어진 게임 화면은 크기가 바뀌었다는 알림이 오지 않음
		if (const UGameViewportClient* ViewportClient = GetWorld()->GetGameViewport(); ViewportClient && ViewportClient->Viewport)
		{
			Settings->SetOutputResolution(ViewportClient->Viewport->GetSizeXY());
		}

		GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->OnGameOver.AddUObject(this, &AStreamPlayerController::ShowGameOver);

		UMissionSubsystem* Missions = GetWorld()->GetSubsystem<UMissionSubsystem>();
		Missions->OnNewGameStarted.AddUObject(this, &AStreamPlayerController::ShowLoanLetter);

		const UStreamSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UStreamSessionSubsystem>();

		if (Session->ShouldShowTitle())
		{
			OpenTitleScreen();
		}
		else
		{
			Missions->StartNewGame(Session->ShouldStartWithTutorial());
		}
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

	if (bScreenPausedGame)
	{
		bScreenPausedGame = false;
		SetPause(false);
	}

	if (bTitleOpen)
	{
		FinishTitleScreen();
	}

	RefreshHandheld();
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void AStreamPlayerController::OpenPauseMenu()
{
	OpenPausedScreen(UStreamUITheme::Get()->PauseMenuClass);
}

void AStreamPlayerController::ShowGameOver()
{
	const UWorld* World = GetWorld();

	if (World->GetSubsystem<USleepSubsystem>()->GetState() == ESleepState::Awake && World->GetSubsystem<UStreamProgressSubsystem>()->IsGameOver())
	{
		CloseScreen();
		OpenPausedScreen(UStreamUITheme::Get()->GameOverClass);
	}
}

void AStreamPlayerController::ShowLoanLetter()
{
	CloseScreen();
	OpenPausedScreen(UStreamUITheme::Get()->LoanLetterClass);
}

bool AStreamPlayerController::OpenPausedScreen(const TSoftClassPtr<UStreamScreenWidget>& ScreenClass)
{
	const TSubclassOf<UStreamScreenWidget> LoadedClass = ScreenClass.LoadSynchronous();

	if (!LoadedClass)
	{
		DEBUG_LOG(TEXT("UI 테마에 화면 클래스가 없음: %s"), *ScreenClass.ToString());
		return false;
	}

	if (!OpenScreen(LoadedClass))
	{
		return false;
	}

	bScreenPausedGame = SetPause(true);
	return true;
}

void AStreamPlayerController::OpenTitleScreen()
{
	const TSubclassOf<UStreamScreenWidget> TitleClass = UStreamUITheme::Get()->TitleScreenClass.LoadSynchronous();

	if (!TitleClass || !OpenScreen(TitleClass))
	{
		DEBUG_LOG(TEXT("타이틀 화면을 열지 못해 바로 게임 시작"));
		return;
	}

	bTitleOpen = true;
	GetWorld()->GetSubsystem<UGameClockSubsystem>()->SetClockPaused(true);

	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TitleCameraTag))
		{
			//나중에 폰을 조종하기 시작해도 시점이 폰으로 돌아가지 않게 함
			bAutoManageActiveCameraTarget = false;
			SetViewTarget(*It);
			return;
		}
	}

	DEBUG_LOG(TEXT("%s 태그가 붙은 카메라가 없어 플레이어 시점으로 타이틀 표시"), *TitleCameraTag.ToString());
}

void AStreamPlayerController::FinishTitleScreen()
{
	bTitleOpen = false;
	GetGameInstance()->GetSubsystem<UStreamSessionSubsystem>()->MarkTitleClosed();
	GetWorld()->GetSubsystem<UGameClockSubsystem>()->SetClockPaused(false);
	bAutoManageActiveCameraTarget = true;

	if (APawn* ControlledPawn = GetPawn())
	{
		SetViewTarget(ControlledPawn);
	}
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

	if (bHandheldOut)
	{
		GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->RecordAction(StreamAction::OpenHandheld);
	}
}

void AStreamPlayerController::RefreshHandheld()
{
	if (Handheld)
	{
		Handheld->SetShown(bHandheldOut && !CurrentScreen);
	}
}

void AStreamPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if WITH_EDITOR
	//에디터와 소리 장치를 함께 쓰므로 플레이를 끝내면 음량을 되돌림
	if (IsLocalController() && GetWorld()->IsPlayInEditor())
	{
		if (FAudioDeviceHandle AudioDevice = GetWorld()->GetAudioDevice())
		{
			AudioDevice->SetTransientPrimaryVolume(1.f);
		}
	}
#endif

	Super::EndPlay(EndPlayReason);
}
