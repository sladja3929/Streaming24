// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayPhase.h"
#include "Data/StreamTuningData.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"
#include "Progress/ChannelTrend.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelTrendTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelTrendTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	//Midnights는 0시의 구독자 수이며 오래된 것부터
	TArray<FChannelDayRecord> MakeDays(const TArray<double>& Midnights)
	{
		TArray<FChannelDayRecord> Days;

		for (const double Subscribers : Midnights)
		{
			Days.Add({ Days.Num() + 1, Subscribers, 0.0, 10.0, GameTime::MinutesPerDay });
		}

		return Days;
	}

	FChannelState MakeState(const TArray<double>& Midnights, double Subscribers)
	{
		FChannelState State;
		State.BroadcastState = EBroadcastState::Live;
		State.PastDays = MakeDays(Midnights);
		State.Subscribers = Subscribers;
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelTrendHistoryTest, "Streaming24.ChannelTrend.History", TestFlags)

bool FChannelTrendHistoryTest::RunTest(const FString& Parameters)
{
	FChannelState State;
	TestFalse(TEXT("첫날에는 오늘 변화가 없음"), ChannelTrend::GetTodayChange(State).IsSet());

	for (int32 Day = 0; Day < ChannelTrend::HistoryDays + 3; ++Day)
	{
		State.Subscribers = Day * 10.0;
		ChannelTrend::RecordMidnight(State, Day + 1);
	}

	TestEqual(TEXT("정한 날 수만 남김"), State.PastDays.Num(), ChannelTrend::HistoryDays);
	TestTrue(TEXT("마지막이 가장 새 기록"), State.PastDays.Last().Subscribers == State.Subscribers && State.PastDays.Last().Day == ChannelTrend::HistoryDays + 3);
	State.Subscribers += 12.0;
	TestEqual(TEXT("오늘 늘어난 수"), ChannelTrend::GetTodayChange(State).Get(0), static_cast<int64>(12));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelTrendDayTest, "Streaming24.ChannelTrend.Day", TestFlags)

bool FChannelTrendDayTest::RunTest(const FString& Parameters)
{
	FChannelState State;
	TestFalse(TEXT("끝난 날이 없으면 평균도 없음"), ChannelTrend::GetWeekAverage(State).IsSet());

	State.Viewers = 10.0;
	ChannelTrend::RecordMinute(State, 0.5);
	State.Viewers = 30.0;
	ChannelTrend::RecordMinute(State, 1.5);
	TestTrue(TEXT("오늘 쌓은 수익과 평균 시청자"), State.Today.Revenue == 2.0 && State.Today.GetAverageViewers() == 20.0);
	TestEqual(TEXT("사고가 없던 오늘"), State.Today.AccidentMinutes, 0);
	State.BroadcastState = EBroadcastState::Accident;
	State.Viewers = 20.0;
	ChannelTrend::RecordMinute(State, 0.0);
	TestEqual(TEXT("사고가 난 시간을 셈"), State.Today.AccidentMinutes, 1);

	ChannelTrend::RecordMidnight(State, 4);
	TestTrue(TEXT("자정에 끝난 날로 넘김"), State.PastDays.Num() == 1 && State.PastDays[0].Day == 4 && State.PastDays[0].Revenue == 2.0);
	TestTrue(TEXT("오늘은 처음부터"), State.Today.Revenue == 0.0 && State.Today.Minutes == 0);
	TestFalse(TEXT("하루를 다 채우지 못한 날뿐이면 평균이 없음"), ChannelTrend::GetWeekAverage(State).IsSet());

	State.Subscribers = 30.0;
	constexpr int32 FullDay = GameTime::MinutesPerDay;
	State.PastDays = { { 1, 10.0, 100.0, 9000.0, FullDay } };

	for (int32 Day = 2; Day <= ChannelTrend::WeekDays + 1; ++Day)
	{
		State.PastDays.Add({ Day, 10.0 + Day, Day % 2 == 0 ? 2.0 : 4.0, 5.0 * FullDay, FullDay });
	}

	const ChannelTrend::FWeekAverage Average = ChannelTrend::GetWeekAverage(State).Get(ChannelTrend::FWeekAverage());
	TestEqual(TEXT("일주일보다 오래된 날은 빼고 평균"), Average.Days, ChannelTrend::WeekDays);
	TestEqual(TEXT("하루 평균 수익"), Average.Revenue, 20.0 / 7.0, 0.0001);
	TestEqual(TEXT("하루 평균 시청자"), Average.Viewers, 5.0, 0.0001);
	TestEqual(TEXT("일주일 동안 늘어난 구독자"), Average.SubscriberChange, static_cast<int64>(20));

	State.PastDays = { { 1, 10.0, 0.1, 10.0, 120 }, { 2, 15.0, 3.0, 5.0 * FullDay, FullDay } };
	const ChannelTrend::FWeekAverage AfterOpening = ChannelTrend::GetWeekAverage(State).Get(ChannelTrend::FWeekAverage());
	TestTrue(TEXT("낮에 연 첫날은 평균에서 뺌"), AfterOpening.Days == 1 && AfterOpening.Revenue == 3.0);
	TestEqual(TEXT("첫날이 끝난 뒤부터 늘어난 구독자"), AfterOpening.SubscriberChange, static_cast<int64>(20));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelTrendFallingTest, "Streaming24.ChannelTrend.FallingDays", TestFlags)

bool FChannelTrendFallingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("기록이 없음"), ChannelTrend::CountFallingDays(MakeState({}, 10.0)), 0);
	TestEqual(TEXT("오늘만 줄어듦"), ChannelTrend::CountFallingDays(MakeState({ 90.0, 100.0 }, 95.0)), 1);
	TestEqual(TEXT("오늘까지 사흘째"), ChannelTrend::CountFallingDays(MakeState({ 90.0, 100.0, 95.0, 90.0 }, 85.0)), 3);
	TestEqual(TEXT("자정 직후라 아직 그대로면 어제까지"), ChannelTrend::CountFallingDays(MakeState({ 100.0, 95.0, 90.0 }, 90.0)), 2);
	TestEqual(TEXT("오늘 늘었으면 끊김"), ChannelTrend::CountFallingDays(MakeState({ 100.0, 95.0, 90.0 }, 91.0)), 0);
	TestEqual(TEXT("일주일을 넘기면 일주일까지만 셈"), ChannelTrend::CountFallingDays(MakeState({ 100.0, 90.0, 80.0, 70.0, 60.0, 50.0, 40.0, 30.0 }, 20.0)), ChannelTrend::WeekDays);
	TestEqual(TEXT("일주일을 넘긴 채 자정이 지나도 그대로"), ChannelTrend::CountFallingDays(MakeState({ 100.0, 90.0, 80.0, 70.0, 60.0, 50.0, 40.0, 30.0 }, 30.0)), ChannelTrend::WeekDays);
	TestEqual(TEXT("화면에 보이는 수가 같으면 줄지 않은 것"), ChannelTrend::CountFallingDays(MakeState({ 100.0 }, 99.8)), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelTrendAdviceTest, "Streaming24.ChannelTrend.Advice", TestFlags)

bool FChannelTrendAdviceTest::RunTest(const FString& Parameters)
{
	UStreamTuningData* Tuning = NewObject<UStreamTuningData>();
	Tuning->StaleNoticeFreshness = 0.6f;
	Tuning->EstablishedSubscribers = 500.0;
	FChannelState State = MakeState({ 100.0 }, 100.0);
	State.LaunchEndMinutes = 1000;
	const auto Choose = [Tuning, &State](int32 TotalMinutes) { return ChannelTrend::ChooseAdvice(*Tuning, State, TotalMinutes); };

	TestTrue(TEXT("개설 직후"), Choose(999) == EChannelAdvice::Launch);
	TestTrue(TEXT("초반 유입이 끝남"), Choose(1000) == EChannelAdvice::None);
	State.PastDays = MakeDays({ 98.0, 99.0, 100.0 });
	TestTrue(TEXT("며칠째 거의 늘지 않음"), Choose(1000) == EChannelAdvice::Slowing);
	State.PastDays = MakeDays({ 90.0, 95.0, 100.0 });
	TestTrue(TEXT("꾸준히 늘어남"), Choose(1000) == EChannelAdvice::Growing);
	State.PastDays = MakeDays({ 100.0, 100.0, 100.0 });
	State.PastDays.Last().ViewerMinutes = 0.0;
	TestTrue(TEXT("쉰 날이 있으면 더뎌졌다고 하지 않음"), Choose(1000) == EChannelAdvice::None);

	State.PastDays = MakeDays({ 90.0, 95.0, 100.0 });
	State.Subscribers = 90.0;
	TestTrue(TEXT("사고 없이 줄었으면 사고 탓으로 하지 않음"), Choose(2000) == EChannelAdvice::Falling);
	State.PastDays[1].AccidentMinutes = 60;
	TestTrue(TEXT("줄기 전에 난 사고는 세지 않음"), Choose(2000) == EChannelAdvice::Falling);
	State.Today.AccidentMinutes = 60;
	TestTrue(TEXT("오늘 난 사고 때문에 줄어듦"), Choose(2000) == EChannelAdvice::AccidentLoss);
	State.Today.AccidentMinutes = 0;
	State.PastDays = MakeDays({ 120.0, 110.0, 100.0 });
	TestTrue(TEXT("새로운 채널은 여러 날 줄어도 폐쇄를 권하지 않음"), Choose(2000) == EChannelAdvice::Falling);
	State.PastDays.Last().AccidentMinutes = 60;
	TestTrue(TEXT("여러 날 주는 동안 사고가 있었음"), Choose(2000) == EChannelAdvice::AccidentLoss);
	State.PastDays = MakeDays({ 130.0, 120.0, 110.0, 100.0 });
	State.Subscribers = 100.0;
	TestTrue(TEXT("내리막에서 막 새로워졌고 오늘은 줄지 않음"), Choose(2000) == EChannelAdvice::Slowing);
	State.Subscribers = 90.0;
	State.PastDays = MakeDays({ 120.0, 110.0, 100.0 });

	State.Freshness = 0.5;
	TestTrue(TEXT("새로운 것 없이 여러 날 줄어듦"), Choose(2000) == EChannelAdvice::FallingForDays);
	State.PastDays = MakeDays({ 100.0 });
	TestTrue(TEXT("새로운 것 없이 오늘 줄어듦"), Choose(2000) == EChannelAdvice::Falling);
	State.Subscribers = 100.0;
	TestTrue(TEXT("아직 줄지는 않음"), Choose(2000) == EChannelAdvice::Stale);

	State.PastDays = MakeDays({ 120.0, 110.0, 100.0 });
	State.Subscribers = 90.0;
	State.BroadcastState = EBroadcastState::Accident;
	TestTrue(TEXT("켜진 방송은 사고가 가장 먼저"), Choose(2000) == EChannelAdvice::Accident);
	State.BroadcastState = EBroadcastState::Offline;
	TestTrue(TEXT("꺼진 채 여러 날 줄어 있음"), Choose(2000) == EChannelAdvice::OfflineFallingForDays);
	State.Freshness = 1.0;
	TestTrue(TEXT("꺼진 방송은 켜기부터"), Choose(2000) == EChannelAdvice::Offline);
	TestTrue(TEXT("꺼진 채 개설 직후"), Choose(999) == EChannelAdvice::OfflineLaunch);
	return true;
}

#endif
