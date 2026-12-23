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

	//클립 보너스를 뺀 채널 고유 유입. 기본 유입 + 업그레이드 + 구독자 시청
	STREAMING24_API double CalculateChannelInflow(const FChannelContext& Context, const FChannelState& State);

	//방송이 정상일 때 시청자가 수렴하는 값
	STREAMING24_API FViewerTarget CalculateViewerTarget(const FChannelContext& Context, const FChannelState& State);

	//방송을 켜고 끔. 끄면 시청자는 즉시 0, 구독자는 유지
	STREAMING24_API void SetBroadcasting(const FChannelContext& Context, FChannelState& State, bool bOn);

	//켜진 방송을 메인 상태에 따라 방송 중·방송 사고로 구분
	STREAMING24_API void RefreshBroadcastState(const FChannelContext& Context, FChannelState& State);

	//게임 1분 진행. 이번 1분의 수익 반환
	STREAMING24_API double AdvanceMinute(const FChannelContext& Context, const UStreamTuningData& Tuning, FChannelState& State);
}
