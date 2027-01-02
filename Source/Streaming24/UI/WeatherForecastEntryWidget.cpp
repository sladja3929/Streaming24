// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/WeatherForecastEntryWidget.h"
#include "UI/Theme/ThemeWidgets.h"
#include "Weather/ForecastSummary.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherForecastEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherForecastEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "WeatherForecastEntry"

void UWeatherForecastEntryWidget::SetForecast(EStreamWeather Weather, bool bNight, bool bCurrent)
{
	const bool bWet = ForecastSummary::IsWet(Weather);
	Card->SetFill(bWet ? EStreamUIColor::ForecastWet : EStreamUIColor::SiteCard, 1.f);
	Card->SetOutline(EStreamUIColor::ForecastAccent, bCurrent ? 3.f : 0.f);
	WeatherIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	WeatherIcon->SetIcon(GetIconName(Weather, bNight));
	WeatherText->SetText(GetWeatherName(Weather));
	WeatherText->SetColorRole(EStreamUIColor::SiteText);

	if (PeriodText)
	{
		PeriodText->SetColorRole(bCurrent ? EStreamUIColor::ForecastAccent : EStreamUIColor::SiteTextMuted);
	}
}

void UWeatherForecastEntryWidget::SetUnknown()
{
	SetPlainText(LOCTEXT("Unknown", "–"));
}

void UWeatherForecastEntryWidget::SetHeader(const FText& Header)
{
	SetPlainText(Header);
}

void UWeatherForecastEntryWidget::SetPeriod(const FText& Period)
{
	if (PeriodText)
	{
		PeriodText->SetText(Period);
	}
}

void UWeatherForecastEntryWidget::SetPlainText(const FText& Text)
{
	Card->SetFill(EStreamUIColor::SiteCard, 0.f);
	Card->SetOutline(EStreamUIColor::ForecastAccent, 0.f);
	WeatherIcon->SetVisibility(ESlateVisibility::Collapsed);
	WeatherText->SetText(Text);
	WeatherText->SetColorRole(EStreamUIColor::SiteTextMuted);
}

FName UWeatherForecastEntryWidget::GetIconName(EStreamWeather Weather, bool bNight)
{
	return bNight && Weather == EStreamWeather::Clear ? FName(TEXT("Forecast_ClearNight")) : UStreamUITheme::MakeIconName(TEXT("Forecast_"), Weather);
}

FText UWeatherForecastEntryWidget::GetWeatherName(EStreamWeather Weather)
{
	return StaticEnum<EStreamWeather>()->GetDisplayNameTextByValue(static_cast<int64>(Weather));
}

#undef LOCTEXT_NAMESPACE
