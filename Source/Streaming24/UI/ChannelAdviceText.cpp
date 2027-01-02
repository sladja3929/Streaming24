// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelAdviceText.h"
#include "Progress/ChannelState.h"
#include "Progress/ChannelTrend.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelAdviceText, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelAdviceText, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ChannelAdviceText"

FText ChannelAdviceText::Headline(EChannelAdvice Advice)
{
	switch (Advice)
	{
	case EChannelAdvice::Offline:
	case EChannelAdvice::OfflineLaunch:
		return LOCTEXT("HeadlineOffline", "방송을 쉬고 있어요");
	case EChannelAdvice::Accident:
		return LOCTEXT("HeadlineAccident", "방송 사고가 났어요");
	case EChannelAdvice::AccidentLoss:
		return LOCTEXT("HeadlineAccidentLoss", "방송 사고로 구독자가 빠졌어요");
	case EChannelAdvice::OfflineFallingForDays:
	case EChannelAdvice::FallingForDays:
		return LOCTEXT("HeadlineFallingForDays", "채널이 내리막이에요");
	case EChannelAdvice::Falling:
		return LOCTEXT("HeadlineFalling", "구독자가 줄고 있어요");
	case EChannelAdvice::Stale:
		return LOCTEXT("HeadlineStale", "인기가 식어 가고 있어요");
	case EChannelAdvice::Slowing:
		return LOCTEXT("HeadlineSlowing", "성장이 더뎌졌어요");
	case EChannelAdvice::Launch:
		return LOCTEXT("HeadlineLaunch", "새 채널로 주목받고 있어요");
	case EChannelAdvice::Growing:
		return LOCTEXT("HeadlineGrowing", "꾸준히 크고 있어요");
	default:
		return LOCTEXT("HeadlineNone", "며칠 더 지켜봐 주세요");
	}
}

FText ChannelAdviceText::Body(EChannelAdvice Advice, const FChannelState& State)
{
	const int32 FallingDays = ChannelTrend::CountFallingDays(State);
	const FText Period = FallingDays >= ChannelTrend::WeekDays ? LOCTEXT("PeriodWeek", "일주일 내내") : FText::Format(LOCTEXT("PeriodDays", "{0}일째"), FallingDays);

	switch (Advice)
	{
	case EChannelAdvice::Offline:
		return LOCTEXT("AdviceOffline", "방송이 꺼져 있는 동안에는 시청자가 들어오지 않아요. 방송을 켜 주세요");
	case EChannelAdvice::OfflineLaunch:
		return LOCTEXT("AdviceOfflineLaunch", "새로 연 채널에는 며칠 동안만 시청자가 더 들어와요. 지금 방송을 켜 주세요");
	case EChannelAdvice::OfflineFallingForDays:
		return FText::Format(LOCTEXT("AdviceOfflineFallingForDays", "구독자가 {0} 줄고 있었어요. 방송을 켜고 클립이나 새 장비로 채널을 새롭게 해 주세요. 폐쇄하고 새로 개설하면 구독자는 0명부터지만 처음 며칠은 시청자가 더 들어와요"), Period);
	case EChannelAdvice::Accident:
		return LOCTEXT("AdviceAccident", "방송 사고로 시청자와 구독자가 빠지고 있어요. 방송을 되살리거나 잠시 꺼 주세요");
	case EChannelAdvice::AccidentLoss:
		return LOCTEXT("AdviceAccidentLoss", "구독자가 줄었어요. 방송 사고가 나면 구독자가 빠지니, 자리를 비우기 전에 방송이 끊기지 않게 준비해 주세요");
	case EChannelAdvice::FallingForDays:
		return FText::Format(LOCTEXT("AdviceFallingForDays", "구독자가 {0} 줄고 있어요. 클립이나 새 장비로 채널을 새롭게 해 주세요. 폐쇄하고 새로 개설하면 구독자는 0명부터지만 처음 며칠은 시청자가 더 들어와요"), Period);
	case EChannelAdvice::Falling:
		return LOCTEXT("AdviceFalling", "오늘은 구독자가 줄고 있어요. 클립을 저장하거나 새 장비를 들여 주세요");
	case EChannelAdvice::Stale:
		return LOCTEXT("AdviceStale", "새로운 게 없어 시청자가 줄고 있어요. 클립을 저장하거나 새 장비를 들여 주세요");
	case EChannelAdvice::Slowing:
		return LOCTEXT("AdviceSlowing", "며칠째 구독자가 거의 늘지 않아요. 아직 들이지 않은 장비가 있다면 채널을 더 키울 수 있어요");
	case EChannelAdvice::Launch:
		return LOCTEXT("AdviceLaunch", "새로 연 채널이라 며칠 동안 시청자가 더 들어와요. 지금 들어온 시청자가 구독자로 남아요");
	default:
		return LOCTEXT("AdviceNone", "영상에 특별한 장면이 보이면 화면을 눌러 클립으로 저장해 주세요. 클립이 새 시청자를 데려와요");
	}
}

bool ChannelAdviceText::IsWarning(EChannelAdvice Advice)
{
	switch (Advice)
	{
	case EChannelAdvice::Accident:
	case EChannelAdvice::AccidentLoss:
	case EChannelAdvice::OfflineFallingForDays:
	case EChannelAdvice::FallingForDays:
	case EChannelAdvice::Falling:
		return true;
	default:
		return false;
	}
}

#undef LOCTEXT_NAMESPACE
