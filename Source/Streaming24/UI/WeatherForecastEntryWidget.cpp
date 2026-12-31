// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/WeatherForecastEntryWidget.h"
#include "Components/TextBlock.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherForecastEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherForecastEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UWeatherForecastEntryWidget::SetForecast(const FText& Period, EStreamWeather Weather, bool bCurrent)
{
	PeriodText->SetText(Period);
	WeatherText->SetText(StaticEnum<EStreamWeather>()->GetDisplayNameTextByValue(static_cast<int64>(Weather)));
	WeatherIcon->SetIcon(UStreamUITheme::MakeIconName(TEXT("Weather_"), Weather));
	SetRenderOpacity(bCurrent ? 1.f : UpcomingOpacity);
}
