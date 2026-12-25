//Fill out your copyright notice in the Description page of Project Settings.

#include "Data/RecordDefinition.h"
#include "Weather/StreamWeather.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordDefinition, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordDefinition, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "RecordDefinition"

FText URecordDefinition::GetFitText() const
{
	TArray<FText> Names;

	//enum의 DisplayName은 패키지 빌드에 들어가지 않아 이름을 따로 적음
	const TPair<float, FText> Phases[] =
	{
		{ PhaseMultipliers.Morning, LOCTEXT("Morning", "아침") },
		{ PhaseMultipliers.Day, LOCTEXT("Day", "낮") },
		{ PhaseMultipliers.Evening, LOCTEXT("Evening", "저녁") },
		{ PhaseMultipliers.Night, LOCTEXT("Night", "밤") }
	};

	for (const TPair<float, FText>& Phase : Phases)
	{
		if (Phase.Key > 1.f)
		{
			Names.Add(Phase.Value);
		}
	}

	for (const EStreamWeather Weather : { EStreamWeather::Clear, EStreamWeather::Cloudy, EStreamWeather::Rain, EStreamWeather::Snow, EStreamWeather::Fog })
	{
		if (WeatherMultipliers.Get(Weather) > 1.f)
		{
			Names.Add(StreamWeather::GetWeatherName(static_cast<int32>(Weather)));
		}
	}

	return FText::Join(INVTEXT(", "), Names);
}

#undef LOCTEXT_NAMESPACE
