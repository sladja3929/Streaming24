// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "WeatherDayRowWidget.generated.h"

class UHorizontalBox;
class UTextBlock;
class UWeatherForecastEntryWidget;

//날짜별 예보 표의 한 줄. 왼쪽에 날짜, 오른쪽에 시간대별 칸
UCLASS(Abstract)
class STREAMING24_API UWeatherDayRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetDay(const FText& Day, const FText& Note);

	//너비가 같은 칸을 오른쪽 끝에 붙임. 칸의 클래스가 지정되지 않았으면 nullptr
	UWeatherForecastEntryWidget* AddCell();
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Weather")
	TSubclassOf<UWeatherForecastEntryWidget> CellClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DayText;

	//날짜 아래의 작은 글
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NoteText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> Cells;
#pragma endregion
};
