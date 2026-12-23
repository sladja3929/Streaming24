// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/StreamScreenWidget.h"
#include "Components/Button.h"
#include "Player/StreamPlayerController.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UStreamScreenWidget::UStreamScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UStreamScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddDynamic(this, &UStreamScreenWidget::RequestClose);
	}
}

void UStreamScreenWidget::AddCloseKeys(TConstArrayView<FKey> Keys)
{
	for (const FKey& Key : Keys)
	{
		CloseKeys.AddUnique(Key);
	}
}

FReply UStreamScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (CloseKeys.Contains(InKeyEvent.GetKey()))
	{
		//화면을 연 키를 계속 누르고 있을 때의 반복 입력은 무시
		if (!InKeyEvent.IsRepeat())
		{
			PressedCloseKey = InKeyEvent.GetKey();
		}

		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UStreamScreenWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	//누를 때 닫으면 이어지는 키 반복이 게임에 새 입력으로 들어가 화면이 다시 열리므로 뗄 때 닫음
	if (PressedCloseKey.IsValid() && InKeyEvent.GetKey() == PressedCloseKey)
	{
		PressedCloseKey = EKeys::Invalid;
		RequestClose();
		return FReply::Handled();
	}

	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

void UStreamScreenWidget::RequestClose()
{
	if (AStreamPlayerController* Controller = GetOwningPlayer<AStreamPlayerController>())
	{
		Controller->CloseScreen();
	}
}
