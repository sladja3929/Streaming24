// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipChannelEntryWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipChannelEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipChannelEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UPipChannelEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SelectButton->OnClicked.AddDynamic(this, &UPipChannelEntryWidget::HandleClicked);
}

void UPipChannelEntryWidget::SetChannel(FName InChannelId, const FText& DisplayName)
{
	ChannelId = InChannelId;
	NameText->SetText(DisplayName);
}

void UPipChannelEntryWidget::SetSelected(bool bSelected)
{
	SelectButton->SetIsEnabled(!bSelected);
}

void UPipChannelEntryWidget::HandleClicked()
{
	OnSelected.ExecuteIfBound(ChannelId);
}
