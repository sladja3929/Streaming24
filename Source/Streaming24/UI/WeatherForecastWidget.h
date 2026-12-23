// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "WeatherForecastWidget.generated.h"

class UGameClockSubsystem;
class UPanelWidget;
class UTextBlock;
class UWeatherForecastEntryWidget;
class UWeatherSubsystem;

//PC 일기예보 페이지. 실제 기후 일정에서 읽으므로 항상 들어맞음. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UWeatherForecastWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Weather")
	TSubclassOf<UWeatherForecastEntryWidget> EntryClass;

	//날짜와 계절
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SeasonText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ForecastList;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UWeatherSubsystem> Weather;

	//목록을 다시 만들어야 하는 시각. 진행 중인 기후가 끝나거나 날짜가 바뀔 때
	int32 RefreshMinutes = 0;
#pragma endregion

#pragma region "Private Functions"
	void Rebuild();

	void HandleMinuteStep(int32 TotalMinutes);

	FText FormatTime(int32 TotalMinutes) const;
#pragma endregion
};
