// Fill out your copyright notice in the Description page of Project Settings.

#include "Weather/ForecastSummary.h"
#include "Weather/WeatherSchedule.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogForecastSummary, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogForecastSummary, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

bool ForecastSummary::IsWet(EStreamWeather Weather)
{
	return Weather == EStreamWeather::Rain || Weather == EStreamWeather::Snow;
}

TOptional<EStreamWeather> ForecastSummary::GetSlotWeather(TConstArrayView<FWeatherPeriod> Periods, int32 Now, int32 StartMinutes, int32 EndMinutes)
{
	TOptional<EStreamWeather> Result;
	//진행 중인 칸에서는 이미 지난 기후를 보이지 않음
	const int32 From = FMath::Max(Now, StartMinutes);

	for (const FWeatherPeriod& Period : Periods)
	{
		if (Period.EndMinutes <= From || Period.StartMinutes >= EndMinutes || From >= EndMinutes)
		{
			continue;
		}

		if (!Result || (IsWet(Period.Weather) && !IsWet(*Result)))
		{
			Result = Period.Weather;
		}
	}

	return Result;
}

TOptional<FWetSpell> ForecastSummary::FindWetSpell(TConstArrayView<FWeatherPeriod> Periods, int32 Now)
{
	for (int32 Index = 0; Index < Periods.Num(); ++Index)
	{
		const FWeatherPeriod& Period = Periods[Index];

		if (Period.EndMinutes > Now && IsWet(Period.Weather))
		{
			FWetSpell Spell;
			Spell.Weather = Period.Weather;
			Spell.StartMinutes = Period.StartMinutes;

			if (Index < Periods.Num() - 1)
			{
				Spell.EndMinutes = Period.EndMinutes;

				if (const EStreamWeather Next = Periods[Index + 1].Weather; IsWet(Next))
				{
					Spell.NextWet = Next;
				}
			}

			return Spell;
		}
	}

	return {};
}
