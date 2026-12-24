// Fill out your copyright notice in the Description page of Project Settings.

#include "Weather/StreamWeather.h"
#include "Clock/DayPhase.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamWeather, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamWeather, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "StreamWeather"

FText StreamWeather::GetWeatherName(int32 Index)
{
	switch (static_cast<EStreamWeather>(Index))
	{
	case EStreamWeather::Clear:
		return LOCTEXT("StreamWeatherClear", "맑음");
	case EStreamWeather::Cloudy:
		return LOCTEXT("StreamWeatherCloudy", "흐림");
	case EStreamWeather::Rain:
		return LOCTEXT("StreamWeatherRain", "비");
	case EStreamWeather::Snow:
		return LOCTEXT("StreamWeatherSnow", "눈");
	case EStreamWeather::Fog:
		return LOCTEXT("StreamWeatherFog", "안개");
	default:
		return FText::GetEmpty();
	}
}

FText StreamWeather::GetSeasonName(int32 Index)
{
	switch (static_cast<EStreamSeason>(Index))
	{
	case EStreamSeason::Spring:
		return LOCTEXT("StreamSeasonSpring", "봄");
	case EStreamSeason::Summer:
		return LOCTEXT("StreamSeasonSummer", "여름");
	case EStreamSeason::Autumn:
		return LOCTEXT("StreamSeasonAutumn", "가을");
	case EStreamSeason::Winter:
		return LOCTEXT("StreamSeasonWinter", "겨울");
	default:
		return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE

EStreamWeather FSeasonWeatherChances::Pick(float Roll, float FogMultiplier) const
{
	const TPair<EStreamWeather, float> Chances[] =
	{
		{ EStreamWeather::Clear, Clear },
		{ EStreamWeather::Cloudy, Cloudy },
		{ EStreamWeather::Rain, Rain },
		{ EStreamWeather::Snow, Snow },
		{ EStreamWeather::Fog, Fog * FogMultiplier }
	};
	float Total = 0.f;

	for (const TPair<EStreamWeather, float>& Chance : Chances)
	{
		Total += Chance.Value;
	}

	float Remaining = Roll * Total;
	EStreamWeather Picked = EStreamWeather::Clear;

	for (const TPair<EStreamWeather, float>& Chance : Chances)
	{
		if (Chance.Value <= 0.f)
		{
			continue;
		}

		//반올림 오차로 끝까지 고르지 못하면 확률이 있는 마지막 기후 사용
		Picked = Chance.Key;
		Remaining -= Chance.Value;

		if (Remaining < 0.f)
		{
			break;
		}
	}

	return Picked;
}

const FSeasonWeatherChances& FWeatherTuning::GetChances(EStreamSeason Season) const
{
	switch (Season)
	{
	case EStreamSeason::Summer:
		return Summer;
	case EStreamSeason::Autumn:
		return Autumn;
	case EStreamSeason::Winter:
		return Winter;
	default:
		return Spring;
	}
}

const FWeatherLook& FWeatherTuning::GetLook(EStreamWeather Weather) const
{
	switch (Weather)
	{
	case EStreamWeather::Cloudy:
		return CloudyLook;
	case EStreamWeather::Rain:
		return RainLook;
	case EStreamWeather::Snow:
		return SnowLook;
	case EStreamWeather::Fog:
		return FogLook;
	default:
		return ClearLook;
	}
}

FWeatherLook FWeatherTuning::GetBlendedLook(const FWeatherWeights& Weights) const
{
	FWeatherLook Result{ 0.f, 0.f, 0.f, FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0.f, 0.f, 0.f };

	for (int32 Index = 0; Index < StreamWeather::WeatherCount; ++Index)
	{
		const EStreamWeather Weather = static_cast<EStreamWeather>(Index);
		const FWeatherLook& Look = GetLook(Weather);
		Result.LightScale += Look.LightScale * Weights[Weather];
		Result.SkyLightScale += Look.SkyLightScale * Weights[Weather];
		Result.AddedFogDensity += Look.AddedFogDensity * Weights[Weather];
		Result.FogTint += Look.FogTint * Weights[Weather];
		Result.RainAmount += Look.RainAmount * Weights[Weather];
		Result.SnowAmount += Look.SnowAmount * Weights[Weather];
		Result.CloudCoverage += Look.CloudCoverage * Weights[Weather];
		Result.Overcast += Look.Overcast * Weights[Weather];
	}

	return Result;
}

void FWeatherSurface::Advance(EStreamWeather Weather, const FWeatherTuning& Tuning, float Minutes)
{
	const auto Move = [Minutes](float Value, bool bRising, float RiseHours, float FallHours)
	{
		const float Hours = FMath::Max(bRising ? RiseHours : FallHours, 0.1f);
		const float Delta = Minutes / (Hours * GameTime::MinutesPerHour);
		return FMath::Clamp(Value + (bRising ? Delta : -Delta), 0.f, 1.f);
	};

	Wetness = Move(Wetness, Weather == EStreamWeather::Rain, Tuning.WetHours, Tuning.DryHours);
	SnowCover = Move(SnowCover, Weather == EStreamWeather::Snow, Tuning.SnowCoverHours, Tuning.SnowMeltHours);
}
