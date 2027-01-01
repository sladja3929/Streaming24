// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/StreamSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/StreamGameUserSettings.h"
#include "UI/Theme/StreamUITheme.h"
#include "UnrealClient.h"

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
	TAutoConsoleVariable<bool> CVarStartWithTutorial(TEXT("Stream.StartWithTutorial"), false, TEXT("타이틀 없이 시작하는 에디터 플레이를 튜토리얼부터 시작"));
}

void UStreamSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Theme = UStreamUITheme::Get();

	UStreamGameUserSettings* Settings = UStreamGameUserSettings::Get();
	Settings->InitializeQuality();
	Settings->ApplyBackgroundSound();
	FViewport::ViewportResizedEvent.AddUObject(this, &UStreamSessionSubsystem::HandleViewportResized);

	//에디터는 다른 창을 쓸 때의 프레임을 자체 설정으로 줄임
	if (!GIsEditor && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &UStreamSessionSubsystem::HandleActivationChanged);
		//불러오는 동안 다른 창으로 옮긴 경우
		HandleActivationChanged(FSlateApplication::Get().IsActive());
	}
}

bool UStreamSessionSubsystem::ShouldShowTitle() const
{
	if (bShowTitle.IsSet())
	{
		return bShowTitle.GetValue();
	}

	return !GetWorld()->IsPlayInEditor() || CVarShowTitleInEditor.GetValueOnGameThread();
}

bool UStreamSessionSubsystem::ShouldStartWithTutorial() const
{
	return CVarStartWithTutorial.GetValueOnGameThread();
}

void UStreamSessionSubsystem::ReturnToTitle()
{
	bShowTitle = true;
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this);
	DEBUG_LOG(TEXT("타이틀로 이동: %s"), *LevelName);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

void UStreamSessionSubsystem::HandleViewportResized(FViewport* Viewport, uint32 Unused)
{
	//에디터에서는 다른 뷰포트의 크기 변화도 들어옴
	const UGameViewportClient* ViewportClient = GetGameInstance()->GetGameViewportClient();

	if (Viewport && ViewportClient && ViewportClient->Viewport == Viewport)
	{
		UStreamGameUserSettings::Get()->SetOutputResolution(Viewport->GetSizeXY());
	}
}

void UStreamSessionSubsystem::HandleActivationChanged(bool bActive)
{
	UStreamGameUserSettings::Get()->SetInBackground(!bActive);
}

void UStreamSessionSubsystem::Deinitialize()
{
	FViewport::ViewportResizedEvent.RemoveAll(this);

	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
	}

	Super::Deinitialize();
}
