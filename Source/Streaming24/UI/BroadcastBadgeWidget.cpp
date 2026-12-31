// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/BroadcastBadgeWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastBadgeWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastBadgeWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UBroadcastBadgeWidget::SetState(EBroadcastState InState)
{
	if (ShownState == InState)
	{
		return;
	}

	ShownState = InState;

	switch (InState)
	{
	case EBroadcastState::Live:
		StateBox->SetFill(EStreamUIColor::Brand);
		StateText->SetColorRole(EStreamUIColor::Text);
		StateText->SetText(INVTEXT("LIVE"));
		break;
	case EBroadcastState::Accident:
		StateBox->SetFill(EStreamUIColor::Warning);
		StateText->SetColorRole(EStreamUIColor::TextInverse);
		StateText->SetText(ChannelState::GetBroadcastStateName(static_cast<int32>(InState)));
		break;
	case EBroadcastState::Offline:
		StateBox->SetFill(EStreamUIColor::SurfaceRaised);
		StateText->SetColorRole(EStreamUIColor::TextMuted);
		StateText->SetText(ChannelState::GetBroadcastStateName(static_cast<int32>(InState)));
		break;
	}
}
