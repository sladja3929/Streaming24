// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/HudChannelEntryWidget.h"
#include "Progress/ChannelState.h"
#include "UI/BroadcastBadgeWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogHudChannelEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogHudChannelEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UHudChannelEntryWidget::SetChannel(FName InChannelId)
{
	ChannelId = InChannelId;

	//전용 아이콘이 없는 채널은 방송 아이콘으로 대신함
	const FName IconName(TEXT("Channel_") + ChannelId.ToString());
	ChannelIcon->SetIcon(UStreamUITheme::Get()->FindIcon(IconName) ? IconName : FName(TEXT("Live")));
}

void UHudChannelEntryWidget::SetState(const FChannelState& InState)
{
	ChannelIcon->SetColorRole(InState.BroadcastState == EBroadcastState::Offline ? EStreamUIColor::TextDisabled : EStreamUIColor::Text);
	StateBadge->SetState(InState.BroadcastState);
}
