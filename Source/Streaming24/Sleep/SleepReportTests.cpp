// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"
#include "Sleep/SleepReport.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSleepReportTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSleepReportTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr int32 SleepStart = 1320;

	FChannelState MakeChannel(FName ChannelId)
	{
		FChannelState State;
		State.ChannelId = ChannelId;
		State.BroadcastState = EBroadcastState::Live;
		State.Viewers = 100.0;
		State.Subscribers = 50.0;
		State.TotalRevenue = 1000.0;
		State.Gauges = { 0.8f };
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSleepReportTotalsTest, "Streaming24.Sleep.Totals", TestFlags)

bool FSleepReportTotalsTest::RunTest(const FString& Parameters)
{
	TArray<FChannelState> Channels = { MakeChannel(TEXT("A")), MakeChannel(TEXT("B")) };
	Channels[1].BroadcastState = EBroadcastState::Offline;
	Channels[1].Viewers = 0.0;

	FSleepReportRecorder Recorder;
	Recorder.Begin(SleepStart, EStreamWeather::Clear, Channels);

	//A는 6분 방송한 뒤 4분 동안 방송 사고, B는 계속 꺼짐
	for (int32 Minute = 1; Minute <= 10; ++Minute)
	{
		const bool bLive = Minute <= 6;
		Channels[0].BroadcastState = bLive ? EBroadcastState::Live : EBroadcastState::Accident;
		Channels[0].Viewers = bLive ? 100.0 : 50.0;
		Channels[0].TotalRevenue += 2.0;
		Channels[0].Subscribers += 1.0;
		Channels[0].Gauges[0] = bLive ? 0.5f : 0.f;
		Recorder.Record(SleepStart + Minute, Minute < 4 ? EStreamWeather::Clear : EStreamWeather::Rain, Channels);
	}

	const FSleepReport Report = Recorder.Finish(Channels);

	if (!TestEqual(TEXT("채널 수"), Report.Channels.Num(), 2) || !TestEqual(TEXT("기후 구간 수"), Report.Weathers.Num(), 2))
	{
		return false;
	}

	const FSleepChannelReport& Channel = Report.Channels[0];
	TestEqual(TEXT("시작"), Report.StartMinutes, SleepStart);
	TestEqual(TEXT("끝"), Report.EndMinutes, SleepStart + 10);
	TestEqual(TEXT("수익은 잠든 뒤 번 몫만"), Channel.Revenue, 20.0);
	TestEqual(TEXT("수익 합계"), Report.GetRevenue(), 20.0);
	TestEqual(TEXT("시작 시청자"), Channel.StartViewers, 100.0);
	TestEqual(TEXT("끝 시청자"), Channel.EndViewers, 50.0);
	TestEqual(TEXT("평균 시청자"), Channel.AverageViewers, 80.0);
	TestEqual(TEXT("시작 구독자"), Channel.StartSubscribers, 50.0);
	TestEqual(TEXT("끝 구독자"), Channel.EndSubscribers, 60.0);
	TestEqual(TEXT("방송 시간"), Channel.LiveMinutes, 6);
	TestEqual(TEXT("방송 사고 시간"), Channel.AccidentMinutes, 4);
	TestEqual(TEXT("첫 방송 사고"), Channel.FirstAccidentMinutes, SleepStart + 7);
	TestEqual(TEXT("시작 게이지"), Channel.StartGauges, TArray<float>({ 0.8f }));
	TestEqual(TEXT("끝 게이지"), Channel.EndGauges, TArray<float>({ 0.f }));

	const FSleepChannelReport& Offline = Report.Channels[1];
	TestEqual(TEXT("꺼진 채널 방송 시간"), Offline.LiveMinutes, 0);
	TestEqual(TEXT("꺼진 채널 방송 사고 시간"), Offline.AccidentMinutes, 0);
	TestEqual(TEXT("꺼진 채널 첫 방송 사고 없음"), Offline.FirstAccidentMinutes, static_cast<int32>(INDEX_NONE));

	TestTrue(TEXT("첫 기후"), Report.Weathers[0].Weather == EStreamWeather::Clear);
	TestTrue(TEXT("바뀐 기후"), Report.Weathers[1].Weather == EStreamWeather::Rain);
	TestEqual(TEXT("기후가 바뀐 시각"), Report.Weathers[1].StartMinutes, SleepStart + 4);
	TestEqual(TEXT("마지막 기후의 끝"), Report.Weathers[1].EndMinutes, SleepStart + 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSleepReportMissedEventsTest, "Streaming24.Sleep.MissedEvents", TestFlags)

bool FSleepReportMissedEventsTest::RunTest(const FString& Parameters)
{
	const FName Known(TEXT("Known"));
	const FName Missed(TEXT("Missed"));
	const FName Ongoing(TEXT("Ongoing"));

	TArray<FChannelState> Channels = { MakeChannel(TEXT("A")) };
	FActiveClipEvent& Event = Channels[0].ActiveClipEvent;
	//잠들기 전에 이미 나타나 있던 이벤트
	Event = { Known, SleepStart + 3, false };

	FSleepReportRecorder Recorder;
	Recorder.Begin(SleepStart, EStreamWeather::Clear, Channels);
	int32 Minute = SleepStart;

	const auto Advance = [&](int32 Minutes)
	{
		for (int32 Index = 0; Index < Minutes; ++Index)
		{
			Recorder.Record(++Minute, EStreamWeather::Clear, Channels);
		}
	};

	Advance(2);
	Event = { Missed, SleepStart + 8, false };
	Advance(5);
	//같은 이벤트가 간격 없이 다시 나타난 경우
	Event = { Missed, SleepStart + 13, false };
	Advance(5);
	Event = FActiveClipEvent();
	Advance(3);
	Event = { Ongoing, SleepStart + 100, false };
	Advance(2);

	const FSleepReport Report = Recorder.Finish(Channels);
	const TArray<FSleepMissedEvent>& Events = Report.Channels[0].MissedEvents;

	if (!TestEqual(TEXT("잠들기 전 이벤트와 진행 중인 이벤트는 제외"), Events.Num(), 2))
	{
		return false;
	}

	TestEqual(TEXT("첫 이벤트"), Events[0].EventId, Missed);
	TestEqual(TEXT("첫 이벤트 시각"), Events[0].StartMinutes, SleepStart + 3);
	TestEqual(TEXT("이어진 이벤트 시각"), Events[1].StartMinutes, SleepStart + 8);

	//다시 시작하면 이전 기록이 남지 않음
	Channels[0].ActiveClipEvent = FActiveClipEvent();
	Recorder.Begin(SleepStart, EStreamWeather::Clear, Channels);
	Recorder.Record(SleepStart + 1, EStreamWeather::Clear, Channels);
	TestTrue(TEXT("새 수면은 빈 기록에서 시작"), Recorder.Finish(Channels).Channels[0].MissedEvents.IsEmpty());
	return true;
}

#endif
