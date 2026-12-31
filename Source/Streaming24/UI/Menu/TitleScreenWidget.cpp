// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/TitleScreenWidget.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Player/StreamPlayerController.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/Menu/ConfirmDialogWidget.h"
#include "UI/Menu/MenuButtonWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogTitleScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogTitleScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "TitleScreen"

void UTitleScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	//이어 할 저장이 없으면 새로 시작을 강조
	const bool bHasSave = GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->HasSavedProgress();
	ContinueButton->SetIsEnabled(bHasSave);
	ContinueButton->SetButtonStyle(bHasSave ? EStreamButtonStyle::Primary : EStreamButtonStyle::Secondary);
	NewGameButton->SetButtonStyle(bHasSave ? EStreamButtonStyle::Secondary : EStreamButtonStyle::Primary);

	ContinueButton->OnClicked.AddUObject(this, &UTitleScreenWidget::HandleContinue);
	NewGameButton->OnClicked.AddUObject(this, &UTitleScreenWidget::HandleNewGame);
	SettingsButton->OnClicked.AddUObject(this, &UTitleScreenWidget::OpenSettings);
	QuitButton->OnClicked.AddUObject(this, &UTitleScreenWidget::QuitGame);
}

void UTitleScreenWidget::HandleContinue()
{
	if (GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->LoadProgress())
	{
		StartGame();
		return;
	}

	StatusText->SetText(LOCTEXT("LoadFailed", "이전 버전의 저장이라 불러올 수 없습니다. 새로 시작해 주세요"));
}

void UTitleScreenWidget::HandleNewGame()
{
	if (!GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->HasSavedProgress())
	{
		StartGame();
		return;
	}

	//저장 파일은 다음에 저장할 때까지 그대로 둠
	ConfirmDialog->Open(LOCTEXT("NewConfirm", "새로 시작할까요?"), LOCTEXT("Overwrite", "다음에 저장하거나 잠들면 지금 저장된 진행을 덮어씁니다."), LOCTEXT("NewAction", "새로 시작"), FSimpleDelegate::CreateUObject(this, &UTitleScreenWidget::StartGame));
}

void UTitleScreenWidget::StartGame()
{
	if (AStreamPlayerController* Controller = GetOwningPlayer<AStreamPlayerController>())
	{
		Controller->CloseScreen();
	}
}

#undef LOCTEXT_NAMESPACE
