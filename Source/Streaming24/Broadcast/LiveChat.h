// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Weather/StreamWeather.h"

struct FChatLineSet;
struct FLiveChatTuning;

//문구를 고르는 기준이 되는 방송 상황
struct FChatSituation
{
	EDayPhase Phase = EDayPhase::Day;

	EStreamWeather Weather = EStreamWeather::Clear;

	bool bAccident = false;
};

struct FChatMessage
{
	//채널 안에서 겹치지 않는 번호. 화면이 새 줄을 가려내는 데 씀
	int32 Serial = 0;

	FText Author;

	FText Text;
};

//채널 하나의 채팅. 저장하지 않음
struct FChatFeed
{
	//오래된 것부터
	TArray<FChatMessage> Messages;

	int32 NextSerial = 0;

	//다음 채팅까지 남은 양. 평균 간격을 1로 보므로 도중에 속도가 바뀌어도 그대로 이어짐
	float Remaining = 0.f;
};

//채팅 속도와 문구를 정하는 계산. 월드를 모름
namespace LiveChat
{
	//1분에 올라오는 채팅 수
	STREAMING24_API float GetMessagesPerMinute(const FLiveChatTuning& Tuning, double Viewers);

	//상황에 맞는 묶음인지 여부
	STREAMING24_API bool Matches(const FChatLineSet& Set, const FChatSituation& Situation);

	//Seconds만큼 흐르는 동안의 채팅을 더함. 오래 비웠어도 남길 수 있는 줄 수까지만 만듦
	//맞는 문구가 없으면 아무것도 더하지 않음
	STREAMING24_API void Advance(const FLiveChatTuning& Tuning, TConstArrayView<FChatLineSet> ChannelLines, const FChatSituation& Situation, double Viewers, float Seconds, FRandomStream& Random, FChatFeed& Feed);
}
