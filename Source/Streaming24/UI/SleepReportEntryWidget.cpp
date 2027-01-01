// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/SleepReportEntryWidget.h"
#include "Broadcast/ClipEvents.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Sleep/SleepReport.h"
#include "UI/GameTimeText.h"
#include "UI/MoneyFormat.h"
#include "UI/SettlementText.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSleepReportEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSleepReportEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "SleepReportEntry"

namespace
{
	FText CountText(double Value)
	{
		return FText::AsNumber(FMath::RoundToInt64(Value));
	}

	void SetTextOrHide(UTextBlock& Block, const FText& Text)
	{
		Block.SetText(Text);
		Block.SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void USleepReportEntryWidget::SetReport(const UChannelDefinition& Definition, const FSleepChannelReport& Report, bool bStale)
{
	NameText->SetText(Definition.DisplayName);
	RevenueText->SetText(FText::Format(LOCTEXT("Revenue", "수익 {0}"), MoneyFormat::Text(Report.Revenue)));
	ViewersText->SetText(FText::Format(LOCTEXT("Viewers", "시청자 {0} → {1} (평균 {2})"), CountText(Report.StartViewers), CountText(Report.EndViewers), CountText(Report.AverageViewers)));

	//표시한 두 수의 차이와 어긋나지 않도록 반올림한 값끼리 뺌
	const int64 SubscriberChange = FMath::RoundToInt64(Report.EndSubscribers) - FMath::RoundToInt64(Report.StartSubscribers);
	const FText Change = FText::AsNumber(SubscriberChange, &FNumberFormattingOptions().SetAlwaysSign(SubscriberChange != 0));
	SubscribersText->SetText(FText::Format(LOCTEXT("Subscribers", "구독자 {0} → {1} ({2})"), CountText(Report.StartSubscribers), CountText(Report.EndSubscribers), Change));

	SetTextOrHide(*NoticeText, bStale ? SettlementText::Stale() : FText::GetEmpty());
	SetTextOrHide(*GaugeText, DescribeGauges(Definition, Report));
	BroadcastText->SetText(DescribeBroadcast(Report));
	BroadcastText->SetColorAndOpacity(UStreamUITheme::Get()->GetColor(Report.AccidentMinutes > 0 ? AccidentColor : NormalColor));
	SetTextOrHide(*MissedText, DescribeMissedEvents(Definition, Report));
}

FText USleepReportEntryWidget::DescribeGauges(const UChannelDefinition& Definition, const FSleepChannelReport& Report)
{
	TArray<FText> Lines;

	for (int32 Index = 0; Index < FMath::Min3(Definition.Gauges.Num(), Report.StartGauges.Num(), Report.EndGauges.Num()); ++Index)
	{
		Lines.Add(FText::Format(LOCTEXT("Gauge", "{0} {1} → {2}"), Definition.Gauges[Index].DisplayName, FText::AsPercent(Report.StartGauges[Index]), FText::AsPercent(Report.EndGauges[Index])));
	}

	return FText::Join(LOCTEXT("GaugeSeparator", ", "), Lines);
}

FText USleepReportEntryWidget::DescribeBroadcast(const FSleepChannelReport& Report)
{
	if (Report.AccidentMinutes > 0)
	{
		return FText::Format(LOCTEXT("Accident", "방송 사고 {0} (첫 사고 {1})"), GameTimeText::Duration(Report.AccidentMinutes), GameTimeText::Clock(Report.FirstAccidentMinutes));
	}

	return Report.LiveMinutes > 0 ? LOCTEXT("NoAccident", "방송 사고 없음") : LOCTEXT("Offline", "카메라를 끄고 잠");
}

FText USleepReportEntryWidget::DescribeMissedEvents(const UChannelDefinition& Definition, const FSleepChannelReport& Report)
{
	TArray<FText> Events;

	for (const FSleepMissedEvent& Missed : Report.MissedEvents)
	{
		if (const FClipEventDefinition* Event = ClipEvents::FindEvent(Definition, Missed.EventId))
		{
			Events.Add(FText::Format(LOCTEXT("MissedEvent", "{0} {1}"), GameTimeText::Clock(Missed.StartMinutes), Event->DisplayName));
		}
	}

	return Events.IsEmpty() ? FText::GetEmpty() : FText::Format(LOCTEXT("Missed", "놓친 장면: {0}"), FText::Join(LOCTEXT("MissedSeparator", ", "), Events));
}

#undef LOCTEXT_NAMESPACE
