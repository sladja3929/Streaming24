// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"
#include "WeatherForecastEntryWidget.generated.h"

class UTextBlock;
class UThemeIcon;

//일기예보 한 줄
UCLASS(Abstract)
class STREAMING24_API UWeatherForecastEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetForecast(const FText& Period, EStreamWeather Weather, bool bCurrent);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PeriodText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> WeatherIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WeatherText;

	//아직 시작하지 않은 예보의 불투명도
	UPROPERTY(EditDefaultsOnly, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float UpcomingOpacity = 0.75f;
#pragma endregion
};
