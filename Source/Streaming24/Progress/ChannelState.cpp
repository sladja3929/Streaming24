// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelState, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelState, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ChannelState"

FText ChannelState::GetBroadcastStateName(int32 Index)
{
	switch (static_cast<EBroadcastState>(Index))
	{
	case EBroadcastState::Offline:
		return LOCTEXT("BroadcastStateOffline", "오프라인");
	case EBroadcastState::Live:
		return LOCTEXT("BroadcastStateLive", "방송 중");
	case EBroadcastState::Accident:
		return LOCTEXT("BroadcastStateAccident", "방송 사고");
	default:
		return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE
