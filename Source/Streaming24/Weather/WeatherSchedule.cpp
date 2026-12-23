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

EStreamWeather FWeatherSchedule::GetWeather(int32 TotalMinutes) const
{
	return GetBlockWeather(TotalMinutes / GetBlockMinutes());
}

FWeatherWeights FWeatherSchedule::GetWeights(double TotalMinutes) const
{
	const int32 BlockMinutes = GetBlockMinutes();
	const int32 Block = FMath::FloorToInt32(TotalMinutes / BlockMinutes);
	const float Elapsed = static_cast<float>(TotalMinutes - static_cast<double>(Block) * BlockMinutes);
	const float Blend = FMath::Clamp(Tuning.BlendMinutes, 0.f, static_cast<float>(BlockMinutes));
	const float Alpha = Block > 0 && Blend > 0.f ? FMath::SmoothStep(0.f, Blend, Elapsed) : 1.f;
	FWeatherWeights Weights;
	Weights[GetBlockWeather(Block)] = Alpha;

	if (Alpha < 1.f)
	{
		//앞뒤 기후가 같으면 합이 1
		Weights[GetBlockWeather(Block - 1)] += 1.f - Alpha;
	}

	return Weights;
}

TArray<FWeatherPeriod> FWeatherSchedule::GetPeriods(int32 FromMinutes, int32 UntilMinutes) const
{
	const int32 BlockMinutes = GetBlockMinutes();
	TArray<FWeatherPeriod> Periods;

	for (int32 Block = FromMinutes / BlockMinutes; Block * BlockMinutes < UntilMinutes; ++Block)
	{
		const EStreamWeather Weather = GetBlockWeather(Block);
		const int32 EndMinutes = (Block + 1) * BlockMinutes;

		if (!Periods.IsEmpty() && Periods.Last().Weather == Weather)
		{
			Periods.Last().EndMinutes = EndMinutes;
			continue;
		}

		Periods.Add({ Weather, Block * BlockMinutes, EndMinutes });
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
