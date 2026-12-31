// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/PauseMenuWidget.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Progress/StreamSessionSubsystem.h"
#include "UI/GameTimeText.h"
#include "UI/Menu/ConfirmDialogWidget.h"
#include "UI/Menu/MenuButtonWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPauseMenuWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPauseMenuWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "PauseMenu"

void UPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	//메뉴가 열려 있는 동안 시간이 멈추므로 한 번만 표시
	TimeText->SetText(GameTimeText::DayAndClock(GetWorld()->GetSubsystem<UGameClockSubsystem>()->GetTotalMinutes()));

	ResumeButton->OnClicked.AddUObject(this, &UPauseMenuWidget::CloseMenu);
	SaveButton->OnClicked.AddUObject(this, &UPauseMenuWidget::HandleSave);
	SettingsButton->OnClicked.AddUObject(this, &UPauseMenuWidget::OpenSettings);
	TitleButton->OnClicked.AddUObject(this, &UPauseMenuWidget::HandleTitle);
	QuitButton->OnClicked.AddUObject(this, &UPauseMenuWidget::HandleQuit);
}

void UPauseMenuWidget::HandleSave()
{
	const bool bSaved = GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->SaveProgress();
	StatusText->SetText(bSaved ? LOCTEXT("Saved", "저장했습니다") : LOCTEXT("SaveFailed", "저장하지 못했습니다"));
}

void UPauseMenuWidget::HandleTitle()
{
	ConfirmDialog->Open(LOCTEXT("TitleConfirm", "타이틀로 돌아갈까요?"), LOCTEXT("Unsaved", "마지막으로 저장한 뒤의 진행은 사라집니다."), LOCTEXT("TitleAction", "타이틀로"), FSimpleDelegate::CreateUObject(this, &UPauseMenuWidget::ReturnToTitle));
}

void UPauseMenuWidget::HandleQuit()
{
	ConfirmDialog->Open(LOCTEXT("QuitConfirm", "게임을 종료할까요?"), LOCTEXT("Unsaved", "마지막으로 저장한 뒤의 진행은 사라집니다."), LOCTEXT("QuitAction", "종료"), FSimpleDelegate::CreateUObject(this, &UPauseMenuWidget::QuitGame));
}

void UPauseMenuWidget::ReturnToTitle()
{
	GetGameInstance()->GetSubsystem<UStreamSessionSubsystem>()->ReturnToTitle();
}

#undef LOCTEXT_NAMESPACE
