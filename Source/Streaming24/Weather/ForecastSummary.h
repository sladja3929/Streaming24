// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"

struct FWeatherPeriod;

//비나 눈이 이어지는 기간 하나
struct FWetSpell
{
	EStreamWeather Weather = EStreamWeather::Rain;
	int32 StartMinutes = 0;

	//예보 범위의 끝까지 이어져 언제 그칠지 모르면 비어 있음
	TOptional<int32> EndMinutes;

	//그치지 않고 비가 눈으로, 눈이 비로 바뀌면 그 기후
	TOptional<EStreamWeather> NextWet;
};

//예보 구간 목록(UWeatherSubsystem::GetForecast)을 일기예보 화면의 칸으로 바꾸는 계산
namespace ForecastSummary
{
	bool IsWet(EStreamWeather Weather);

	//StartMinutes부터 EndMinutes 전까지의 칸에 보일 기후. 칸 안에 비나 눈이 있으면 그것을 먼저 보이고, 없으면 칸에서 처음 나오는 기후
	//이미 지났거나 예보 범위 밖이면 비어 있음
	TOptional<EStreamWeather> GetSlotWeather(TConstArrayView<FWeatherPeriod> Periods, int32 Now, int32 StartMinutes, int32 EndMinutes);

	//지금 내리거나 가장 먼저 내릴 비나 눈. 예보 안에 없으면 비어 있음
	TOptional<FWetSpell> FindWetSpell(TConstArrayView<FWeatherPeriod> Periods, int32 Now);
}
