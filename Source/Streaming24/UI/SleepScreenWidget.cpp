// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/SleepScreenWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Sleep/SleepSubsystem.h"
#include "UI/GameTimeText.h"
#include "UI/MoneyFormat.h"
#include "UI/SettlementText.h"
#include "UI/SleepReportEntryWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSleepScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSleepScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "SleepScreen"

void USleepScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SleepClockText->SetText(FText::GetEmpty());
	ReportPanel->SetVisibility(ESlateVisibility::Collapsed);
	Sleep = GetWorld()->GetSubsystem<USleepSubsystem>();

	if (Sleep)
	{
		Sleep->OnReportReady.AddUObject(this, &USleepScreenWidget::ShowReport);
	}
}

void USleepScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (Sleep && Sleep->GetState() == ESleepState::Sleeping)
	{
		SleepClockText->SetText(GameTimeText::Clock(GetWorld()->GetSubsystem<UGameClockSubsystem>()->GetTotalMinutes()));
	}
}

FReply USleepScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	//자는 동안 누른 키로 리포트가 나오자마자 닫히지 않게 함
	if (!Sleep || Sleep->GetState() != ESleepState::Report)
	{
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USleepScreenWidget::RequestClose()
{
	//화면을 닫는 일은 수면이 끝났다는 신호를 받은 쪽이 처리
	if (Sleep)
	{
		Sleep->DismissReport();
	}
}

void USleepScreenWidget::ShowReport()
{
	const FSleepReport& Report = Sleep->GetReport();
	SleepClockText->SetVisibility(ESlateVisibility::Collapsed);
	ReportPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	PeriodText->SetText(FText::Format(LOCTEXT("Period", "{0} ~ {1} ({2})"), GameTimeText::DayAndClock(Report.StartMinutes), GameTimeText::DayAndClock(Report.EndMinutes), GameTimeText::Duration(Report.EndMinutes - Report.StartMinutes)));
	TotalText->SetText(FText::Format(LOCTEXT("Total", "자는 동안 수익 {0}"), MoneyFormat::Text(Report.GetRevenue())));

	if (SettlementText)
	{
		SettlementText->SetText(DescribeSettlement(Report));
		SettlementText->SetVisibility(Report.Settlement ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	WeatherText->SetText(DescribeWeathers(Report));
	SaveText->SetText(Report.bSaved ? LOCTEXT("Saved", "자동 저장됨") : LOCTEXT("SaveFailed", "자동 저장에 실패했습니다"));
	//게임 오버에서는 일부러 저장하지 않음
	SaveText->SetVisibility(Report.bGameOver ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ChannelList->ClearChildren();

	if (!EntryClass)
	{
		DEBUG_LOG(TEXT("EntryClass가 없어 채널별 결과를 만들지 않음: %s"), *GetNameSafe(this));
		return;
	}

	const UBroadcastSimSubsystem* Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();

	for (const FSleepChannelReport& Channel : Report.Channels)
	{
		//저장에는 있지만 레벨에 없는 채널은 계산되지 않으므로 표시하지 않음
		const AChannelStation* Station = Simulation ? Simulation->FindStation(Channel.ChannelId) : nullptr;

		if (!Station)
		{
			continue;
		}

		if (USleepReportEntryWidget* Entry = CreateWidget<USleepReportEntryWidget>(this, EntryClass))
		{
			Entry->SetReport(*Station->GetDefinition(), Channel, Report.Settlement && Report.Settlement->StaleChannels.Contains(Channel.ChannelId));
			ChannelList->AddChild(Entry);
		}
	}
}

FText USleepScreenWidget::DescribeSettlement(const FSleepReport& Report)
{
	if (!Report.Settlement)
	{
		return FText::GetEmpty();
	}

	const FText Revenue = FText::Format(LOCTEXT("Settlement", "0시 정산: {0}"), SettlementText::Revenue(*Report.Settlement));
	const FText Loan = SettlementText::Loan(*Report.Settlement);
	return Loan.IsEmpty() ? Revenue : FText::Format(LOCTEXT("SettlementWithLoan", "{0}\n{1}"), Revenue, Loan);
}

FText USleepScreenWidget::DescribeWeathers(const FSleepReport& Report)
{
	TArray<FText> Periods;

	for (const FWeatherPeriod& Period : Report.Weathers)
	{
		const FText Name = StaticEnum<EStreamWeather>()->GetDisplayNameTextByValue(static_cast<int64>(Period.Weather));
		Periods.Add(Periods.IsEmpty() ? Name : FText::Format(LOCTEXT("WeatherChange", "{0} {1}부터"), Name, GameTimeText::Clock(Period.StartMinutes)));
	}

	return FText::Format(LOCTEXT("Weather", "기후: {0}"), FText::Join(LOCTEXT("WeatherArrow", " → "), Periods));
}

void USleepScreenWidget::NativeDestruct()
{
	if (Sleep)
	{
		Sleep->OnReportReady.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
