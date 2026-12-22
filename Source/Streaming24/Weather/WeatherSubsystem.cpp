// Fill out your copyright notice in the Description page of Project Settings.

#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

bool UWeatherSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWeatherSubsystem::SetForcedWeather(TOptional<EStreamWeather> InWeather)
{
	const EStreamWeather Previous = GetWeather();
	ForcedWeather = InWeather;

	if (GetWeather() != Previous)
	{
		OnWeatherChanged.Broadcast(GetWeather());
	}
}
