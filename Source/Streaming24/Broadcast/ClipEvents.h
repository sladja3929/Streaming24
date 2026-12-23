// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UChannelDefinition;
struct FChannelContext;
struct FChannelState;
struct FClipEventDefinition;
struct FClipTuning;

enum class EClipResult : uint8
{
	Saved,
	//지금 진행 중인 이벤트가 없음
	NoEvent,
	//이번 이벤트를 이미 저장함
	AlreadySaved,
	//카메라가 꺼져 있어 찍을 화면이 없음
	Offline
};

//클립 이벤트의 추첨·진행·보너스 계산식. 월드를 모르므로 평소·수면·테스트가 같은 코드를 사용
//추첨은 시드·채널·시각만으로 정해져 호출 순서나 저장·로드에 영향받지 않음
namespace ClipEvents
{
	//없으면 nullptr
	STREAMING24_API const FClipEventDefinition* FindEvent(const UChannelDefinition& Definition, FName EventId);

	//구간·기후·계절·선택지 조건이 모두 맞는지 여부
	STREAMING24_API bool MeetsConditions(const FClipEventDefinition& Event, const FChannelContext& Context, const FChannelState& State);

	//1분마다 이벤트가 시작될 확률. 최소 간격을 뺀 나머지 시간에 고르게 나누어 하루 평균 횟수를 맞춤
	STREAMING24_API float GetStartChance(float EventsPerDay, float MinGapHours);

	//조건이 맞는 이벤트 중 하나를 상대 확률로 고름. Roll은 0 이상 1 미만. 고를 것이 없으면 nullptr
	STREAMING24_API const FClipEventDefinition* Pick(const FChannelContext& Context, const FChannelState& State, float Roll);

	//조건과 확률을 따지지 않고 바로 시작. 진행 중인 이벤트는 교체
	STREAMING24_API void Start(const FClipEventDefinition& Event, const FClipTuning& Tuning, int32 TotalMinutes, FChannelState& State);

	//게임 1분 진행. 보너스를 줄이고, 끝난 이벤트를 정리하고, 새 이벤트를 추첨. 방송 계산 뒤에 호출
	STREAMING24_API void AdvanceMinute(const FChannelContext& Context, const FClipTuning& Tuning, int32 Seed, FChannelState& State);

	//진행 중인 이벤트를 클립으로 저장하고 유입 보너스를 더함. 이벤트 하나에 한 번만 가능
	STREAMING24_API EClipResult Save(const FChannelContext& Context, const FClipTuning& Tuning, FChannelState& State);
}
