// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"
#include "WeatherSchedule.generated.h"

struct FDayPhaseSchedule;

//같은 기후가 이어지는 기간. 시각은 1일차 0시부터 누적한 게임 분이며 끝은 포함하지 않음
USTRUCT(BlueprintType)
struct FWeatherPeriod
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	EStreamWeather Weather = EStreamWeather::Clear;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	int32 StartMinutes = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Weather")
	int32 EndMinutes = 0;

	bool Contains(int32 TotalMinutes) const { return TotalMinutes >= StartMinutes && TotalMinutes < EndMinutes; }
};

//시드와 시각만으로 기후를 계산. 상태가 없어 예보·시간 건너뛰기·로드가 항상 실제 기후와 일치
struct STREAMING24_API FWeatherSchedule
{
	const FWeatherTuning& Tuning;

	const FDayPhaseSchedule& PhaseSchedule;

	int32 Seed = 0;

	//값이 있으면 모든 날을 이 계절로 계산. 디버그용
	TOptional<EStreamSeason> ForcedSeason;

	//추첨한 기후 대신 쓰는 구간. 겹치면 뒤의 항목이 우선. 진행에 저장되므로 예보와 로드에도 똑같이 반영
	TConstArrayView<FWeatherPeriod> Overrides;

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

	//그 시각이 속한 구간. 추첨 단위와 Overrides의 경계에서 나뉘므로 이웃한 구간의 기후가 같을 수 있음
	FWeatherPeriod GetSpan(int32 TotalMinutes) const;
};
