// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/StreamMenuScreen.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/Menu/ConfirmDialogWidget.h"
#include "UI/Menu/SettingsPanelWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamMenuScreen, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamMenuScreen, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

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
