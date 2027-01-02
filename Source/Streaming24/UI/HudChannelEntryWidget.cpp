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

namespace
{
	//방송을 끈 채널의 아이콘
	constexpr float OfflineOpacity = 0.45f;
}

void UHudChannelEntryWidget::SetState(const FChannelState& InState)
{
	ChannelIcon->SetChannelIcon(InState.ChannelId, InState.Icon);
	ChannelIcon->SetRenderOpacity(InState.BroadcastState == EBroadcastState::Offline ? OfflineOpacity : 1.f);
	StateBadge->SetState(InState.BroadcastState);
}
