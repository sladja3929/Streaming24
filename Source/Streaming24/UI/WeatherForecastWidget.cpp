// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/WeatherForecastWidget.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "UI/WeatherForecastEntryWidget.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherForecastWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherForecastWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "WeatherForecast"

void UWeatherForecastWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();

	if (!Clock || !Weather)
	{
		return;
	}

	Clock->OnMinuteStep.RemoveAll(this);
	Clock->OnMinuteStep.AddUObject(this, &UWeatherForecastWidget::HandleMinuteStep);
	Weather->OnScheduleChanged.RemoveAll(this);
	Weather->OnScheduleChanged.AddUObject(this, &UWeatherForecastWidget::Rebuild);
	Rebuild();
}

void UWeatherForecastWidget::HandleMinuteStep(int32 TotalMinutes)
{
	if (TotalMinutes >= RefreshMinutes)
	{
		Rebuild();
	}
}

void UWeatherForecastWidget::Rebuild()
{
	const int32 Now = Clock->GetTotalMinutes();
	const FText Season = StaticEnum<EStreamSeason>()->GetDisplayNameTextByValue(static_cast<int64>(Weather->GetSeason()));
	SeasonText->SetText(FText::Format(LOCTEXT("Season", "{0}일차 · {1}"), Clock->GetDay(), Season));
	RefreshMinutes = Clock->GetDay() * GameTime::MinutesPerDay;
	ForecastList->ClearChildren();

	if (!EntryClass)
	{
		DEBUG_LOG(TEXT("EntryClass가 없어 예보를 만들지 않음: %s"), *GetNameSafe(this));
		return;
	}

	const TArray<FWeatherPeriod> Periods = Weather->GetForecast(Clock->GetTuning().Weather.ForecastHours);

	for (int32 Index = 0; Index < Periods.Num(); ++Index)
	{
		const FWeatherPeriod& Period = Periods[Index];
		UWeatherForecastEntryWidget* Entry = CreateWidget<UWeatherForecastEntryWidget>(this, EntryClass);

		if (!Entry)
		{
			continue;
		}

		const bool bCurrent = Period.StartMinutes <= Now;
		const FText Start = bCurrent ? LOCTEXT("Now", "지금") : FormatTime(Period.StartMinutes);
		//예보 범위 밖에서도 같은 기후가 이어질 수 있어 마지막 항목은 끝을 표시하지 않음
		const bool bLast = Index == Periods.Num() - 1;
		const FText PeriodText = bLast ? FText::Format(LOCTEXT("OpenPeriod", "{0}부터"), Start) : FText::Format(LOCTEXT("Period", "{0} ~ {1}"), Start, FormatTime(Period.EndMinutes));
		Entry->SetForecast(PeriodText, Period.Weather, bCurrent);
		ForecastList->AddChild(Entry);

		if (bCurrent)
		{
			RefreshMinutes = FMath::Min(RefreshMinutes, Period.EndMinutes);
		}
	}
}

FText UWeatherForecastWidget::FormatTime(int32 TotalMinutes) const
{
	const int32 Day = TotalMinutes / GameTime::MinutesPerDay + 1;
	FText DayText;

	switch (Day - Clock->GetDay())
	{
	case 0:
		DayText = LOCTEXT("Today", "오늘");
		break;
	case 1:
		DayText = LOCTEXT("Tomorrow", "내일");
		break;
	default:
		DayText = FText::Format(LOCTEXT("Day", "{0}일차"), Day);
		break;
	}

	const int32 MinuteOfDay = TotalMinutes % GameTime::MinutesPerDay;
	const FString Time = FString::Printf(TEXT("%02d:%02d"), MinuteOfDay / GameTime::MinutesPerHour, MinuteOfDay % GameTime::MinutesPerHour);
	return FText::Format(LOCTEXT("DayTime", "{0} {1}"), DayText, FText::FromString(Time));
}

void UWeatherForecastWidget::NativeDestruct()
{
	if (Clock)
	{
		Clock->OnMinuteStep.RemoveAll(this);
	}

	if (Weather)
	{
		Weather->OnScheduleChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
