// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/StreamMenuScreen.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Mission/MissionSubsystem.h"
#include "Player/StreamPlayerController.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/Menu/ConfirmDialogWidget.h"
#include "UI/Menu/SettingsPanelWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamMenuScreen, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamMenuScreen, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "StreamMenuScreen"

UStreamMenuScreen::UStreamMenuScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CloseKeys = { EKeys::Escape };
}

void UStreamMenuScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SettingsPanel->OnBack.BindUObject(this, &UStreamMenuScreen::CloseSettings);
	SettingsPanel->SetVisibility(ESlateVisibility::Collapsed);
	StatusText->SetText(FText::GetEmpty());
}

void UStreamMenuScreen::RequestClose()
{
	if (ConfirmDialog->IsOpen())
	{
		ConfirmDialog->Close();
	}
	else if (SettingsPanel->IsVisible())
	{
		CloseSettings();
	}
	else
	{
		CloseMenu();
	}
}

void UStreamMenuScreen::CloseMenu()
{
	Super::RequestClose();
}

void UStreamMenuScreen::OpenSettings()
{
	SettingsPanel->Refresh();
	MainPanel->SetVisibility(ESlateVisibility::Collapsed);
	SettingsPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UStreamMenuScreen::CloseSettings()
{
	SettingsPanel->Save();
	SettingsPanel->SetVisibility(ESlateVisibility::Collapsed);
	MainPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UStreamMenuScreen::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UStreamMenuScreen::AskNewGame()
{
	FText Body = LOCTEXT("SkipInfo", "건너뛰면 모닥불과 레코드판 채널을 모두 갖춘 2일차부터 시작합니다.");

	//저장 파일은 다음에 저장할 때까지 그대로 둠
	if (GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->HasSavedProgress())
	{
		Body = FText::Format(LOCTEXT("OverwriteFormat", "{0}\n다음에 저장하거나 잠들면 지금 저장된 진행을 덮어씁니다."), Body);
	}

	ConfirmDialog->OpenChoice(LOCTEXT("NewConfirm", "새로 시작할까요?"), Body,
		LOCTEXT("TutorialAction", "튜토리얼부터"), FSimpleDelegate::CreateUObject(this, &UStreamMenuScreen::StartNewGame, true),
		LOCTEXT("SkipAction", "튜토리얼 건너뛰기"), FSimpleDelegate::CreateUObject(this, &UStreamMenuScreen::StartNewGame, false));
}

void UStreamMenuScreen::StartNewGame(bool bTutorial)
{
	//새 게임이 시작되며 여는 편지를 닫지 않도록 메뉴를 먼저 닫음
	UMissionSubsystem* Missions = GetWorld()->GetSubsystem<UMissionSubsystem>();
	EnterGame();
	Missions->StartNewGame(bTutorial);
}

void UStreamMenuScreen::EnterGame()
{
	if (AStreamPlayerController* Controller = GetOwningPlayer<AStreamPlayerController>())
	{
		Controller->CloseScreen();
	}
}

#undef LOCTEXT_NAMESPACE
