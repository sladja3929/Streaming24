// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"

struct FDayPhaseSchedule;

//같은 기후가 이어지는 기간. 시각은 1일차 0시부터 누적한 게임 분이며 끝은 포함하지 않음
struct FWeatherPeriod
{
	EStreamWeather Weather = EStreamWeather::Clear;

	int32 StartMinutes = 0;

	int32 EndMinutes = 0;
};

//시드와 시각만으로 기후를 계산. 상태가 없어 예보·시간 건너뛰기·로드가 항상 실제 기후와 일치
struct STREAMING24_API FWeatherSchedule
{
	const FWeatherTuning& Tuning;

	const FDayPhaseSchedule& PhaseSchedule;

	int32 Seed = 0;

	//값이 있으면 모든 날을 이 계절로 계산. 디버그용
	TOptional<EStreamSeason> ForcedSeason;

	EStreamSeason GetSeason(int32 TotalMinutes) const;

	EStreamWeather GetWeather(int32 TotalMinutes) const;

	//기후가 바뀐 뒤 BlendMinutes 동안 직전 기후와 섞음
	FWeatherWeights GetWeights(double TotalMinutes) const;

	//FromMinutes가 속한 구간의 시작부터 같은 기후끼리 묶어 반환
	TArray<FWeatherPeriod> GetPeriods(int32 FromMinutes, int32 UntilMinutes) const;

	//처음부터 기후를 겪은 지면 상태
	FWeatherSurface CalculateSurface(int32 TotalMinutes) const;

private:
	int32 GetBlockMinutes() const;

	EStreamWeather GetBlockWeather(int32 Block) const;
};
