// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Data/ChannelModifiers.h"
#include "UObject/Object.h"
#include "Weather/StreamWeather.h"
#include "ChannelBehavior.generated.h"

class UChannelDefinition;
class UChannelMaterialDefinition;
struct FChannelState;

//채널 계산에 필요한 외부 조건. 한 번의 계산 동안만 사용
struct FChannelContext
{
	const UChannelDefinition& Definition;
	FDayPhaseWeights PhaseWeights;
	EStreamWeather Weather = EStreamWeather::Clear;
	FChannelModifiers Modifiers;
	EStreamSeason Season = EStreamSeason::Spring;
	EDayPhase Phase = EDayPhase::Day;

	//1일차 0시부터 누적한 게임 분
	int32 TotalMinutes = 0;

	//추첨에 쓰는 시드 (진행마다 다름)
	int32 Seed = 0;

	//잠든 시각 (누적 게임 분). 깨어 있으면 INDEX_NONE
	int32 SleepStartMinutes = INDEX_NONE;

	float RealSecondsPerGameHour = 60.f;

	//지금 내리는 비의 세기 (0~1). 비가 시작하고 그칠 때는 서서히 바뀜
	float RainStrength = 0.f;

	//튜토리얼처럼 사건이 정해진 대로만 일어나는 동안. 무작위로 새 사건을 일으키지 않음
	bool bScriptedEvents = false;

	//신선도가 0일 때 남는 기본 유입의 비율
	float StaleInflowRatio = 0.2f;

	bool IsAsleep() const { return SleepStartMinutes != INDEX_NONE; }
};

//채널별 규칙. 공통 코드는 이 인터페이스만 알고, 기본 구현은 게이지가 일정하게 줄고 비면 꺼지는 단순 규칙
//채널 정의 에셋 안의 객체를 그대로 쓰므로 진행 상태를 멤버로 두지 않음. 상태는 FChannelState에만 저장
UCLASS(EditInlineNew, DefaultToInstanced)
class STREAMING24_API UChannelBehavior : public UObject
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//채널을 처음 열거나 저장을 읽은 뒤 채널 고유 상태의 빈 값을 채움. 이미 있는 값은 바꾸지 않음
	virtual void PrepareState(const UChannelDefinition& Definition, FChannelState& State) const;

	//게임 1분만큼 게이지와 채널 고유 상태 갱신. 방송 상태나 개설 여부와 관계없이 호출
	virtual void AdvanceMinute(const FChannelContext& Context, FChannelState& State) const;

	//메인이 꺼진 상태인지 여부. 방송을 켜 둔 채 true면 방송 사고
	virtual bool IsMainOff(const FChannelContext& Context, const FChannelState& State) const;

	//게이지 보충. 받아들일 수 없으면 상태를 바꾸지 않고 false 반환
	virtual bool Refill(const FChannelContext& Context, FChannelState& State, int32 GaugeIndex, float Amount) const;

	//재료 1개 사용. 받아들일 수 없으면 상태를 바꾸지 않고 false 반환. 기본은 재료에 적힌 게이지를 회복량만큼 보충
	//가능 여부를 판정할 때도 상태 사본으로 매 프레임 호출되므로 State 변경 외의 동작(로그, 난수, 연출) 금지
	virtual bool UseMaterial(const FChannelContext& Context, FChannelState& State, const UChannelMaterialDefinition& Material) const;

	//시간대·기후 표 외에 상황에 따라 목표 시청자에 곱하는 배율
	virtual float GetViewerMultiplier(const FChannelContext& Context, const FChannelState& State) const;

	//클립 이벤트 조건에 적힌 선택지(튼 장르, 진열한 장식 등)가 지금 적용 중인지 여부. 기본은 항상 false
	virtual bool HasChoice(const FChannelContext& Context, const FChannelState& State, FName Choice) const;

	//임무 조건에 쓰는 채널 고유 상태의 값. 모르는 이름이면 0
	virtual int32 GetStatusCount(const FChannelContext& Context, const FChannelState& State, FName Status) const;
#pragma endregion
};
