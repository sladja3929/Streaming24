// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UStreamTuningData;
struct FChannelState;

//채널 분석이 채널마다 하나씩 보여 주는 안내의 종류
enum class EChannelAdvice : uint8
{
	//알릴 것이 없고, 기록이 모자라 자라는 중인지도 아직 모름
	None,
	//방송이 꺼져 있음
	Offline,
	//방송이 꺼진 채 개설 직후의 유입이 많은 기간이 지나가는 중
	OfflineLaunch,
	//방송이 꺼져 있고, 끄기 전까지 여러 날 이어서 구독자가 줄어듦
	OfflineFallingForDays,
	//방송 사고로 시청자와 구독자가 빠지는 중
	Accident,
	//구독자가 주는 동안 방송 사고가 있었고 채널은 아직 새로움. 지나간 사고 때문이므로 폐쇄를 권하지 않음
	AccidentLoss,
	//새로운 것이 없어 여러 날 이어서 구독자가 줄어듦. 폐쇄하고 다시 여는 길을 알려 줌
	FallingForDays,
	//오늘 구독자가 줄어듦. 여러 날 줄었어도 채널이 아직 새로우면 폐쇄를 권하지 않고 이 안내를 씀
	Falling,
	//아직 줄지는 않지만 새로운 것이 없어 시청자가 빠지는 중
	Stale,
	//줄지도 낡지도 않았지만 며칠째 구독자가 거의 늘지 않음. 업그레이드로 한도를 올릴 때
	Slowing,
	//며칠 동안 구독자가 꾸준히 늘어남
	Growing,
	//개설한 직후라 유입이 많은 기간
	Launch
};

//하루 기록을 남기고 구독자 추이를 해석. 월드를 모름
namespace ChannelTrend
{
	//이만큼 이어서 줄면 더 세지 않고 일주일 내내로 알림
	constexpr int32 WeekDays = 7;

	//남겨 두는 기록 수. 분석 화면의 그래프가 보여 주는 지난 날 수이며, 자정 직후에도 일주일을 셀 수 있게 WeekDays보다 많아야 함
	constexpr int32 HistoryDays = 13;

	//며칠 이어서 줄면 FallingForDays로 보는지
	constexpr int32 LongFallDays = 3;

	//이만큼의 자정 기록 동안 늘어난 비율이 SlowGrowthRatio에 못 미치면 Slowing
	constexpr int32 SlowGrowthDays = 3;
	constexpr double SlowGrowthRatio = 0.05;

	//1분을 계산할 때마다 호출. 오늘의 수익과 시청자를 더함
	STREAMING24_API void RecordMinute(FChannelState& State, double Revenue);

	//자정마다 호출. 끝난 날 FinishedDay의 기록을 남기고 오늘을 새로 시작
	STREAMING24_API void RecordMidnight(FChannelState& State, int32 FinishedDay);

	//처음 열거나 다시 연 채널로 보고 모든 기록을 지움
	STREAMING24_API void Reset(FChannelState& State);

	//오늘 0시부터 바뀐 구독자 수. 화면에 보이는 정수끼리 비교. 아직 자정을 넘긴 적이 없으면 비어 있음
	STREAMING24_API TOptional<int64> GetTodayChange(const FChannelState& State);

	//오늘까지 이어서 구독자가 줄어든 날 수. WeekDays까지만 셈. 오늘 아직 바뀌지 않았으면 어제까지, 오늘 늘었으면 0
	STREAMING24_API int32 CountFallingDays(const FChannelState& State);

	//최근 WeekDays 안에서 0시부터 24시까지 다 채운 날들의 평균과 구독자 변화. 그런 날이 없으면 비어 있음
	struct FWeekAverage
	{
		//그 날들이 시작할 때부터 지금까지 늘거나 준 구독자 수. 화면에 보이는 수로 셈
		int64 SubscriberChange = 0;
		double Revenue = 0.0;
		double Viewers = 0.0;
		int32 Days = 0;
	};

	STREAMING24_API TOptional<FWeekAverage> GetWeekAverage(const FChannelState& State);

	STREAMING24_API EChannelAdvice ChooseAdvice(const UStreamTuningData& Tuning, const FChannelState& State, int32 TotalMinutes);
}
