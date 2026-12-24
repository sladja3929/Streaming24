// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Progress/ChannelState.h"
#include "StreamSaveGame.generated.h"

UCLASS()
class STREAMING24_API UStreamSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//저장 구조의 의미가 바뀔 때 올림. 필드 추가만으로는 올리지 않음
	static constexpr int32 CurrentVersion = 1;

	//깨어난 시각이 기록되지 않은 데이터
	static constexpr int32 NoWakeMinutes = MIN_int32;

	//0이면 버전이 기록되지 않은 데이터
	UPROPERTY()
	int32 Version = 0;

	UPROPERTY()
	int32 TotalMinutes = 0;

	UPROPERTY()
	double Money = 0.0;

	UPROPERTY()
	TArray<FChannelState> Channels;

	//상점 항목별 구매 횟수 (ItemId → 횟수)
	UPROPERTY()
	TMap<FName, int32> Purchases;

	UPROPERTY()
	bool bGoalReached = false;

	//기후 일정을 정하는 시드. 기록되지 않은 데이터는 0을 시드로 사용
	UPROPERTY()
	int32 WeatherSeed = 0;

	//마지막으로 깨어난 시각
	UPROPERTY()
	int32 WakeMinutes = NoWakeMinutes;
#pragma endregion

#pragma region "Public Functions"
	//깨어난 시각이 없는 이전 저장은 저장한 시각에 깨어난 것으로 봄
	int32 GetWakeMinutes() const { return WakeMinutes == NoWakeMinutes ? TotalMinutes : FMath::Min(WakeMinutes, TotalMinutes); }
#pragma endregion
};
