// Fill out your copyright notice in the Description page of Project Settings.

#include "Weather/WeatherSchedule.h"
#include "Clock/DayPhase.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherSchedule, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherSchedule, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//이웃한 입력도 서로 무관한 값이 되도록 비트를 섞음 (MurmurHash3 finalizer)
	//식을 바꾸면 기존 저장의 기후 일정이 달라지므로 엔진 함수 대신 직접 유지
	uint32 MixBits(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x85ebca6b;
		Value ^= Value >> 13;
		Value *= 0xc2b2ae35;
		Value ^= Value >> 16;
		return Value;
	}
}

int32 FWeatherSchedule::GetBlockMinutes() const
{
	return FMath::Max(Tuning.BlockHours, 1) * GameTime::MinutesPerHour;
}

EStreamSeason FWeatherSchedule::GetSeason(int32 TotalMinutes) const
{
	if (ForcedSeason)
	{
		return *ForcedSeason;
	}

	const int32 DayIndex = TotalMinutes / GameTime::MinutesPerDay;
	const int32 SeasonIndex = static_cast<int32>(Tuning.FirstSeason) + DayIndex / FMath::Max(Tuning.SeasonLengthDays, 1);
	return static_cast<EStreamSeason>(SeasonIndex % StreamWeather::SeasonCount);
}

EStreamWeather FWeatherSchedule::GetBlockWeather(int32 Block) const
{
	const int32 StartMinutes = Block * GetBlockMinutes();
	const int32 MiddleOfDay = (StartMinutes + GetBlockMinutes() / 2) % GameTime::MinutesPerDay;
	const float FogMultiplier = PhaseSchedule.GetPhase(MiddleOfDay) == EDayPhase::Morning ? Tuning.MorningFogMultiplier : 1.f;

	const uint32 Hash = MixBits(static_cast<uint32>(Seed) ^ MixBits(static_cast<uint32>(Block) + 1));
	const float Roll = static_cast<float>(Hash >> 8) / static_cast<float>(1 << 24);
	return Tuning.GetChances(GetSeason(StartMinutes)).Pick(Roll, FogMultiplier);
}

FWeatherPeriod FWeatherSchedule::GetSpan(int32 TotalMinutes) const
{
	const int32 BlockMinutes = GetBlockMinutes();
	const int32 Block = TotalMinutes / BlockMinutes;
	FWeatherPeriod Span{ GetBlockWeather(Block), Block * BlockMinutes, (Block + 1) * BlockMinutes };

	for (const FWeatherPeriod& Override : Overrides)
	{
		if (Override.Contains(TotalMinutes))
		{
			Span.Weather = Override.Weather;
			Span.StartMinutes = FMath::Max(Span.StartMinutes, Override.StartMinutes);
			Span.EndMinutes = FMath::Min(Span.EndMinutes, Override.EndMinutes);
		}
		else if (Override.StartMinutes < Override.EndMinutes && TotalMinutes < Override.StartMinutes)
		{
			Span.EndMinutes = FMath::Min(Span.EndMinutes, Override.StartMinutes);
		}
		else if (Override.StartMinutes < Override.EndMinutes)
		{
			Span.StartMinutes = FMath::Max(Span.StartMinutes, Override.EndMinutes);
		}
	}

	return Span;
}

EStreamWeather FWeatherSchedule::GetWeather(int32 TotalMinutes) const
{
	return GetSpan(TotalMinutes).Weather;
}

FWeatherWeights FWeatherSchedule::GetWeights(double TotalMinutes) const
{
	const float Blend = FMath::Clamp(Tuning.BlendMinutes, 0.f, static_cast<float>(GetBlockMinutes()));
	const FWeatherPeriod Current = GetSpan(FMath::FloorToInt32(TotalMinutes));
	int32 StartMinutes = Current.StartMinutes;
	FWeatherWeights Weights;

	//기후가 같은 채로 나뉜 구간은 이어진 것으로 보고 실제로 바뀐 시각까지 거슬러 올라감
	while (StartMinutes > 0 && TotalMinutes - StartMinutes < Blend)
	{
		const FWeatherPeriod Previous = GetSpan(StartMinutes - 1);

		if (Previous.Weather != Current.Weather)
		{
			const float Alpha = FMath::SmoothStep(0.f, Blend, static_cast<float>(TotalMinutes - StartMinutes));
			Weights[Current.Weather] = Alpha;
			Weights[Previous.Weather] = 1.f - Alpha;
			return Weights;
		}

		StartMinutes = Previous.StartMinutes;
	}

	Weights[Current.Weather] = 1.f;
	return Weights;
}

TArray<FWeatherPeriod> FWeatherSchedule::GetPeriods(int32 FromMinutes, int32 UntilMinutes) const
{
	TArray<FWeatherPeriod> Periods;

	for (FWeatherPeriod Span = GetSpan(FromMinutes); Span.StartMinutes < UntilMinutes; Span = GetSpan(Span.EndMinutes))
	{
		if (!Periods.IsEmpty() && Periods.Last().Weather == Span.Weather)
		{
			Periods.Last().EndMinutes = Span.EndMinutes;
			continue;
		}

		Periods.Add(Span);
	}

	return Periods;
}

FWeatherSurface FWeatherSchedule::CalculateSurface(int32 TotalMinutes) const
{
	FWeatherSurface Surface;

	for (const FWeatherPeriod& Period : GetPeriods(0, TotalMinutes))
	{
		Surface.Advance(Period.Weather, Tuning, FMath::Min(Period.EndMinutes, TotalMinutes) - Period.StartMinutes);
	}

	return Surface;
}
