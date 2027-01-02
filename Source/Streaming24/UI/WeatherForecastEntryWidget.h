// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"
#include "WeatherForecastEntryWidget.generated.h"

class UTextBlock;
class UThemeBorder;
class UThemeIcon;
class UThemeTextBlock;

//일기예보의 칸 하나. 시간별 예보와 날짜별 표가 함께 씀
UCLASS(Abstract)
class STREAMING24_API UWeatherForecastEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//bNight이면 맑은 날씨를 달로 표시. bCurrent이면 지금 시각의 칸으로 강조
	void SetForecast(EStreamWeather Weather, bool bNight, bool bCurrent);

	//지난 시각이나 예보 범위 밖의 칸
	void SetUnknown();

	//표의 머리글처럼 글만 있는 칸
	void SetHeader(const FText& Header);

	//시각을 따로 적는 칸에서만 보임
	void SetPeriod(const FText& Period);

	static FName GetIconName(EStreamWeather Weather, bool bNight);

	static FText GetWeatherName(EStreamWeather Weather);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> Card;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UThemeTextBlock> PeriodText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> WeatherIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> WeatherText;
#pragma endregion

private:
#pragma region "Private Functions"
	//아이콘 없이 흐린 글만 보임
	void SetPlainText(const FText& Text);
#pragma endregion
};
