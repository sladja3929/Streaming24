// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UStreamTuningData;
struct FChannelContext;
struct FChannelState;

//목표 시청자와 그 근거. 오버레이에도 같은 값을 표시
struct FViewerTarget
{
	double Viewers = 0.0;
	float Quality = 1.f;

	//시간대·기후 표와 채널 규칙의 추가 배율을 모두 곱한 값
	float Multiplier = 1.f;
};

//채널 하나의 방송 계산식. 월드를 모르므로 평소·수면·테스트가 같은 코드를 사용
namespace BroadcastSimulation
{
	//게이지가 여럿이면 가장 낮은 품질, 없으면 1
	STREAMING24_API float CalculateQuality(const FChannelContext& Context, const FChannelState& State);

	//차이가 HalfLifeMinutes 동안 절반으로 줄어드는 1분 유지 비율
	STREAMING24_API double GetKeepRatioPerMinute(double HalfLifeMinutes);

	//구독자가 많을수록 1에 가까워지는, 새로운 것이 없어도 버티는 정도(0~1)
	STREAMING24_API double CalculateEstablishment(const UStreamTuningData& Tuning, double Subscribers);

	//클립·업그레이드로 신선도를 올림. 1을 넘지 않음
	STREAMING24_API void RaiseFreshness(FChannelState& State, float Gain);

	//클립 보너스를 뺀 채널 고유 유입. 신선도에 따라 줄어드는 기본 유입·업그레이드 + 구독자 시청. bWithLaunch가 false면 개설 직후의 배율을 뺌
	STREAMING24_API double CalculateChannelInflow(const FChannelContext& Context, const FChannelState& State, bool bWithLaunch = true);

	//방송이 정상일 때 시청자가 수렴하는 값
	STREAMING24_API FViewerTarget CalculateViewerTarget(const FChannelContext& Context, const FChannelState& State);

	//방송을 켜고 끔. 끄면 시청자는 즉시 0, 구독자는 유지
	STREAMING24_API void SetBroadcasting(const FChannelContext& Context, FChannelState& State, bool bOn);

	//켜진 방송을 메인 상태에 따라 방송 중·방송 사고로 구분
	STREAMING24_API void RefreshBroadcastState(const FChannelContext& Context, FChannelState& State);

	//게임 1분 진행. 이번 1분의 수익 반환
	STREAMING24_API double AdvanceMinute(const FChannelContext& Context, const UStreamTuningData& Tuning, FChannelState& State);

	//신선도가 알릴 만큼 낮은지 여부. 더 내려가지 않고 멈춘 채널도 포함
	STREAMING24_API bool IsStale(const UStreamTuningData& Tuning, const FChannelState& State);

	//새로운 것이 없어 신선도가 알릴 만큼 낮고 더 내려가는 중인지 여부
	STREAMING24_API bool IsGoingStale(const UStreamTuningData& Tuning, const FChannelState& State);
}
