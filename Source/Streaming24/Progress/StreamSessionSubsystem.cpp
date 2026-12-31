// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/StreamSessionSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/StreamGameUserSettings.h"
#include "UI/Theme/StreamUITheme.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSessionSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSessionSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	TAutoConsoleVariable<bool> CVarShowTitleInEditor(TEXT("Stream.ShowTitleInEditor"), false, TEXT("에디터 플레이도 타이틀 화면부터 시작"));
}

void UStreamSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Theme = UStreamUITheme::Get();
	UStreamGameUserSettings::Get()->InitializeQuality();
}

bool UStreamSessionSubsystem::ShouldShowTitle() const
{
	if (bShowTitle.IsSet())
	{
		return bShowTitle.GetValue();
	}

	return !GetWorld()->IsPlayInEditor() || CVarShowTitleInEditor.GetValueOnGameThread();
}

void UStreamSessionSubsystem::ReturnToTitle()
{
	bShowTitle = true;
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this);
	DEBUG_LOG(TEXT("타이틀로 이동: %s"), *LevelName);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}
