// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Progress/DailySettlement.h"
#include "Weather/StreamWeather.h"
#include "Weather/WeatherSchedule.h"

struct FChannelState;

//자는 동안 시작해서 깨기 전에 끝난 클립 이벤트
struct FSleepMissedEvent
{
	FName EventId;

	int32 StartMinutes = 0;
};

//자는 동안 채널 하나에 일어난 일
struct FSleepChannelReport
{
	FName ChannelId;

	double StartViewers = 0.0;
	double EndViewers = 0.0;

	//방송이 꺼져 있던 시간까지 포함한 평균
	double AverageViewers = 0.0;

	double StartSubscribers = 0.0;
	double EndSubscribers = 0.0;

	double Revenue = 0.0;

	int32 LiveMinutes = 0;
	int32 AccidentMinutes = 0;

	//방송 사고가 처음 기록된 시각. 없었으면 INDEX_NONE
	int32 FirstAccidentMinutes = INDEX_NONE;

	TArray<float> StartGauges;
	TArray<float> EndGauges;

	TArray<FSleepMissedEvent> MissedEvents;
};

//수면 한 번의 결과. 시각은 1일차 0시부터 누적한 게임 분
struct FSleepReport
{
	int32 StartMinutes = 0;
	int32 EndMinutes = 0;

	TArray<FSleepChannelReport> Channels;

	//겪은 순서대로. 강제한 기후도 그대로 반영
	TArray<FWeatherPeriod> Weathers;

	//자는 동안 0시를 지나 이루어진 하루 정산
	TOptional<FDailySettlement> Settlement;

	//깨어난 직후의 자동 저장 성공 여부
	bool bSaved = false;

	//자는 동안의 정산에서 대출을 갚지 못해 집을 잃었는지 여부
	bool bGameOver = false;

	STREAMING24_API double GetRevenue() const;
};

//시뮬레이션이 실제로 계산한 값을 스텝마다 받아 리포트로 집계. 월드를 모름
class STREAMING24_API FSleepReportRecorder
{
public:
#pragma region "Public Functions"
	//잠들기 직전 상태를 기준으로 기록 시작
	void Begin(int32 TotalMinutes, EStreamWeather Weather, TConstArrayView<FChannelState> Channels);

	//스텝 하나의 방송 계산이 모두 끝난 뒤 호출
	void Record(int32 TotalMinutes, EStreamWeather Weather, TConstArrayView<FChannelState> Channels);

	//아직 진행 중인 이벤트는 깨어서 클립할 수 있으므로 놓친 이벤트에서 제외
	FSleepReport Finish(TConstArrayView<FChannelState> Channels);
#pragma endregion

private:
#pragma region "Private Variables"
	//채널별 집계에 쓰는 중간 값. Report.Channels와 같은 순서
	struct FChannelProgress
	{
		double StartRevenue = 0.0;
		double ViewerMinutes = 0.0;

		//마지막으로 본 이벤트. 종료 시각까지 같아야 같은 이벤트
		FName LastEventId;
		int32 LastEventEndMinutes = 0;
	};

	FSleepReport Report;

	TArray<FChannelProgress> Progresses;
#pragma endregion

#pragma region "Private Functions"
	void AddChannel(const FChannelState& State);
#pragma endregion
};
