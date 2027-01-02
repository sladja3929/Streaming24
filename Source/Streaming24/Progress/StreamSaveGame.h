// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Mission/MissionProgress.h"
#include "Progress/ChannelState.h"
#include "Progress/DailySettlement.h"
#include "Weather/WeatherSchedule.h"
#include "StreamSaveGame.generated.h"

struct FNewGameStart;

UCLASS()
class STREAMING24_API UStreamSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//저장 구조의 의미가 바뀔 때 올림. 필드 추가만으로는 올리지 않음
	//2: 금액이 달러로 바뀌고 수익을 매일 0시에 정산
	static constexpr int32 CurrentVersion = 2;

	//깨어난 시각이 기록되지 않은 데이터
	static constexpr int32 NoWakeMinutes = MIN_int32;

	//0이면 버전이 기록되지 않은 데이터
	UPROPERTY()
	int32 Version = 0;

	UPROPERTY()
	int32 TotalMinutes = 0;

	UPROPERTY()
	double Money = 0.0;

	//다음 정산 때 받을 수익
	UPROPERTY()
	double PendingRevenue = 0.0;

	UPROPERTY()
	FDailySettlement LastSettlement;

	UPROPERTY()
	TArray<FChannelState> Channels;

	//장비는 있지만 열려 있지 않은 채널. 아직 개설하지 않았거나 폐쇄한 경우
	UPROPERTY()
	TArray<FChannelState> ClosedChannels;

	//상점 항목별 구매 횟수 (ItemId → 횟수)
	UPROPERTY()
	TMap<FName, int32> Purchases;

	UPROPERTY()
	FLoanState Loan;

	//기후 일정을 정하는 시드. 기록되지 않은 데이터는 0을 시드로 사용
	UPROPERTY()
	int32 WeatherSeed = 0;

	//마지막으로 깨어난 시각
	UPROPERTY()
	int32 WakeMinutes = NoWakeMinutes;

	UPROPERTY()
	FMissionProgress Missions;

	//추첨한 기후 대신 쓰는 구간
	UPROPERTY()
	TArray<FWeatherPeriod> WeatherOverrides;

	//채널과 관계없이 세는 행동 (행동 이름 → 횟수)
	UPROPERTY()
	TMap<FName, int32> ActionCounts;
#pragma endregion

#pragma region "Public Functions"
	//새 게임의 처음 상태. 튜토리얼이면 끝날 때까지 날씨를 맑음으로 고정
	static UStreamSaveGame* MakeNewGame(const FNewGameStart& Start, bool bTutorial, int32 Seed);

	//기상 저장을 덮어쓸 자리. 같은 날 → 비었거나 다른 게임의 저장 → 되돌아온 뒤 버려진 앞날 → 가장 오래된 날 순서. Slots의 빈 자리는 nullptr
	static int32 PickWakeSlot(TConstArrayView<const UStreamSaveGame*> Slots, int32 Seed, int32 TotalMinutes);

	//지금 버전으로 읽을 수 있는 저장인지 여부
	bool IsReadable() const { return Version == CurrentVersion; }

	//깨어난 시각이 없는 이전 저장은 저장한 시각에 깨어난 것으로 봄
	int32 GetWakeMinutes() const { return WakeMinutes == NoWakeMinutes ? TotalMinutes : FMath::Min(WakeMinutes, TotalMinutes); }
#pragma endregion
};
