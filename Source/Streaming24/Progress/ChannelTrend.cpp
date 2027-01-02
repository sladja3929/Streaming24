// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/ChannelTrend.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Clock/DayPhase.h"
#include "Data/StreamTuningData.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelTrend, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelTrend, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	int64 ToShown(double Subscribers)
	{
		return FMath::RoundToInt64(Subscribers);
	}

	//줄지도 낡지도 않은 채널이 자라는 중인지. 기록이 모자라거나 그동안 방송을 쉬었으면 None
	EChannelAdvice ChooseGrowth(const FChannelState& State)
	{
		if (State.PastDays.Num() < ChannelTrend::SlowGrowthDays)
		{
			return EChannelAdvice::None;
		}

		for (int32 Ago = 0; Ago < ChannelTrend::SlowGrowthDays - 1; ++Ago)
		{
			if (State.PastDays.Last(Ago).ViewerMinutes <= 0.0)
			{
				return EChannelAdvice::None;
			}
		}

		const double Before = State.PastDays.Last(ChannelTrend::SlowGrowthDays - 1).Subscribers;
		return State.Subscribers - Before <= Before * ChannelTrend::SlowGrowthRatio ? EChannelAdvice::Slowing : EChannelAdvice::Growing;
	}

	//구독자가 이어서 준 날들과 오늘 가운데 방송 사고가 난 날이 있었는지
	bool HadAccidentWhileFalling(const FChannelState& State)
	{
		if (State.Today.AccidentMinutes > 0)
		{
			return true;
		}

		const int32 PastFallingDays = ChannelTrend::CountFallingDays(State) - (ChannelTrend::GetTodayChange(State).Get(0) < 0 ? 1 : 0);

		for (int32 Ago = 0; Ago < PastFallingDays; ++Ago)
		{
			if (State.PastDays.Last(Ago).AccidentMinutes > 0)
			{
				return true;
			}
		}

		return false;
	}
}

void ChannelTrend::RecordMinute(FChannelState& State, double Revenue)
{
	State.Today.Revenue += Revenue;
	State.Today.ViewerMinutes += State.Viewers;
	State.Today.AccidentMinutes += State.BroadcastState == EBroadcastState::Accident ? 1 : 0;
	++State.Today.Minutes;
}

void ChannelTrend::RecordMidnight(FChannelState& State, int32 FinishedDay)
{
	State.Today.Day = FinishedDay;
	State.Today.Subscribers = State.Subscribers;
	State.PastDays.Add(State.Today);
	State.PastDays.RemoveAt(0, FMath::Max(State.PastDays.Num() - HistoryDays, 0));
	State.Today = FChannelDayRecord();
}

void ChannelTrend::Reset(FChannelState& State)
{
	State.PastDays.Reset();
	State.Today = FChannelDayRecord();
}

TOptional<int64> ChannelTrend::GetTodayChange(const FChannelState& State)
{
	return State.PastDays.IsEmpty() ? TOptional<int64>() : ToShown(State.Subscribers) - ToShown(State.PastDays.Last().Subscribers);
}

int32 ChannelTrend::CountFallingDays(const FChannelState& State)
{
	const int64 Today = GetTodayChange(State).Get(0);

	if (Today > 0)
	{
		return 0;
	}

	int32 Days = Today < 0 ? 1 : 0;

	for (int32 Index = State.PastDays.Num() - 1; Index > 0 && ToShown(State.PastDays[Index].Subscribers) < ToShown(State.PastDays[Index - 1].Subscribers); --Index)
	{
		++Days;
	}

	return FMath::Min(Days, WeekDays);
}

TOptional<ChannelTrend::FWeekAverage> ChannelTrend::GetWeekAverage(const FChannelState& State)
{
	FWeekAverage Average;

	//낮에 연 날처럼 하루를 다 채우지 못한 날은 하루 수익을 낮춰 보이게 하므로 뺌
	while (Average.Days < FMath::Min(State.PastDays.Num(), WeekDays) && State.PastDays.Last(Average.Days).Minutes >= GameTime::MinutesPerDay)
	{
		++Average.Days;
	}

	if (Average.Days == 0)
	{
		return {};
	}

	Average.SubscriberChange = ToShown(State.Subscribers) - ToShown(State.PastDays.Last(FMath::Min(Average.Days, State.PastDays.Num() - 1)).Subscribers);

	for (int32 Index = State.PastDays.Num() - Average.Days; Index < State.PastDays.Num(); ++Index)
	{
		Average.Revenue += State.PastDays[Index].Revenue / Average.Days;
		Average.Viewers += State.PastDays[Index].GetAverageViewers() / Average.Days;
	}

	return Average;
}

EChannelAdvice ChannelTrend::ChooseAdvice(const UStreamTuningData& Tuning, const FChannelState& State, int32 TotalMinutes)
{
	const bool bLaunching = TotalMinutes < State.LaunchEndMinutes;
	const bool bStale = BroadcastSimulation::IsStale(Tuning, State);
	const bool bFallingForDays = CountFallingDays(State) >= LongFallDays;

	if (State.BroadcastState == EBroadcastState::Offline)
	{
		if (bFallingForDays && bStale)
		{
			return EChannelAdvice::OfflineFallingForDays;
		}

		return bLaunching ? EChannelAdvice::OfflineLaunch : EChannelAdvice::Offline;
	}

	if (State.BroadcastState == EBroadcastState::Accident)
	{
		return EChannelAdvice::Accident;
	}

	const bool bFallingToday = GetTodayChange(State).Get(0) < 0;

	if (!bStale && (bFallingForDays || bFallingToday) && HadAccidentWhileFalling(State))
	{
		return EChannelAdvice::AccidentLoss;
	}

	if (bStale && bFallingForDays)
	{
		return EChannelAdvice::FallingForDays;
	}

	if (bFallingToday)
	{
		return EChannelAdvice::Falling;
	}

	if (BroadcastSimulation::IsGoingStale(Tuning, State))
	{
		return EChannelAdvice::Stale;
	}

	if (bLaunching)
	{
		return EChannelAdvice::Launch;
	}

	return ChooseGrowth(State);
}
