// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelIconChoiceWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelIconChoiceWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelIconChoiceWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	constexpr float SelectedRingWidth = 3.f;
}

void UChannelIconChoiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Button->OnClicked.AddDynamic(this, &UChannelIconChoiceWidget::HandleClicked);
}

void UChannelIconChoiceWidget::Show(const FChannelIcon& InIcon, bool bSelected)
{
	Icon->SetIcon(InIcon);
	Ring->SetOutline(EStreamUIColor::Text, bSelected ? SelectedRingWidth : 0.f);
}

void UChannelIconChoiceWidget::HandleClicked()
{
	OnChosen.ExecuteIfBound();
}
