// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/WeatherDayRowWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "UI/WeatherForecastEntryWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherDayRowWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherDayRowWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UWeatherDayRowWidget::SetDay(const FText& Day, const FText& Note)
{
	DayText->SetText(Day);
	NoteText->SetText(Note);
	NoteText->SetVisibility(Note.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

UWeatherForecastEntryWidget* UWeatherDayRowWidget::AddCell()
{
	UWeatherForecastEntryWidget* Cell = CellClass ? CreateWidget<UWeatherForecastEntryWidget>(this, CellClass) : nullptr;

	if (!Cell)
	{
		DEBUG_LOG(TEXT("CellClass가 없어 예보 칸을 만들지 않음: %s"), *GetNameSafe(this));
		return nullptr;
	}

	Cells->AddChildToHorizontalBox(Cell)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	return Cell;
}
