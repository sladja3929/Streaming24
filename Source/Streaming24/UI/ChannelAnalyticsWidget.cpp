// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelAnalyticsWidget.h"
#include "Components/TextBlock.h"
#include "Data/StreamTuningData.h"
#include "Progress/ChannelState.h"
#include "Progress/ChannelTrend.h"
#include "UI/ChannelAdviceText.h"
#include "UI/MoneyFormat.h"
#include "UI/Theme/ThemeWidgets.h"
#include "UI/Theme/TrendChart.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelAnalyticsWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelAnalyticsWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ChannelAnalyticsWidget"

namespace
{
	FText FormatPeople(double Count)
	{
		return FText::Format(LOCTEXT("People", "{0}명"), FText::AsNumber(FMath::RoundToInt64(Count)));
	}

	FText FormatChange(int64 Change)
	{
		FNumberFormattingOptions Options;
		Options.SetAlwaysSign(Change != 0);
		return FText::AsNumber(Change, &Options);
	}
}

void UChannelAnalyticsWidget::Refresh(const FChannelState& State, int32 TotalMinutes)
{
	RefreshAdvice(State, TotalMinutes);
	RefreshNumbers(State);
	RefreshCharts(State);
}

void UChannelAnalyticsWidget::RefreshAdvice(const FChannelState& State, int32 TotalMinutes)
{
	const EChannelAdvice Advice = ChannelTrend::ChooseAdvice(*UStreamTuningData::Get(), State, TotalMinutes);
	HeadlineText->SetText(ChannelAdviceText::Headline(Advice));
	HeadlineText->SetColorRole(ChannelAdviceText::IsWarning(Advice) ? EStreamUIColor::Warning : EStreamUIColor::Text);
	AdviceText->SetText(ChannelAdviceText::Body(Advice, State));
}

void UChannelAnalyticsWidget::RefreshNumbers(const FChannelState& State)
{
	TodayRevenueText->SetText(MoneyFormat::Text(State.Today.Revenue));
	TodayRevenueNote->SetText(FText::Format(LOCTEXT("PerHour", "지금 시간당 {0}"), MoneyFormat::Text(State.RevenuePerHour)));
	SubscribersText->SetText(FormatPeople(State.Subscribers));
	const TOptional<ChannelTrend::FWeekAverage> Average = ChannelTrend::GetWeekAverage(State);
	const TOptional<int64> TodayChange = ChannelTrend::GetTodayChange(State);

	if (Average && Average->Days > 1)
	{
		SubscribersNote->SetText(FText::Format(LOCTEXT("SubscribersNote", "최근 {0}일 동안 {1}명"), Average->Days, FormatChange(Average->SubscriberChange)));
	}
	else
	{
		SubscribersNote->SetText(TodayChange ? FText::Format(LOCTEXT("SinceYesterday", "어제보다 {0}명"), FormatChange(*TodayChange)) : LOCTEXT("NoSubscribersNote", "추이는 자정이 지나면 나와요"));
	}

	if (Average)
	{
		const FText Period = Average->Days == 1 ? LOCTEXT("Yesterday", "어제 하루") : FText::Format(LOCTEXT("Period", "최근 {0}일"), Average->Days);
		DailyRevenueText->SetText(MoneyFormat::Text(Average->Revenue));
		DailyRevenueNote->SetText(FText::Format(LOCTEXT("AverageNote", "{0} 평균"), Period));
		ViewersText->SetText(FormatPeople(Average->Viewers));
		ViewersNote->SetText(FText::Format(LOCTEXT("ViewersNote", "{0} 평균   ·   지금 {1}"), Period, FormatPeople(State.Viewers)));
		return;
	}

	//다 채운 날이 없으면 아직 하루치를 말할 수 없음
	DailyRevenueText->SetText(LOCTEXT("NoValue", "-"));
	DailyRevenueNote->SetText(LOCTEXT("NoDailyNote", "0시부터 하루를 채우면 나와요"));
	ViewersText->SetText(FormatPeople(State.Today.GetAverageViewers()));
	ViewersNote->SetText(FText::Format(LOCTEXT("TodayViewersNote", "오늘 평균   ·   지금 {0}"), FormatPeople(State.Viewers)));
}

void UChannelAnalyticsWidget::RefreshCharts(const FChannelState& State)
{
	TotalRevenueText->SetText(FText::Format(LOCTEXT("Total", "처음 연 날부터 모두 {0}"), MoneyFormat::Text(State.TotalRevenue)));
	const bool bHasDays = !State.PastDays.IsEmpty();
	SubscribersChart->SetVisibility(bHasDays ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	RevenueChart->SetVisibility(bHasDays ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	SubscribersEmpty->SetVisibility(bHasDays ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	RevenueEmpty->SetVisibility(bHasDays ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	TArray<FTrendChartPoint> Subscribers;
	TArray<FTrendChartPoint> Revenue;

	for (const FChannelDayRecord& Day : State.PastDays)
	{
		const FText Label = FText::Format(LOCTEXT("Day", "{0}일차"), Day.Day);
		Subscribers.Add({ Day.Subscribers, Label });
		Revenue.Add({ Day.Revenue, Label });
	}

	Subscribers.Add({ State.Subscribers, LOCTEXT("Now", "지금"), true });
	Revenue.Add({ State.Today.Revenue, LOCTEXT("Today", "오늘"), true });
	SubscribersChart->SetPoints(MoveTemp(Subscribers), ETrendChartUnit::Count);
	RevenueChart->SetPoints(MoveTemp(Revenue), ETrendChartUnit::Money);
}

#undef LOCTEXT_NAMESPACE
