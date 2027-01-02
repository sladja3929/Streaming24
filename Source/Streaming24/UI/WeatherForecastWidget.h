// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"
#include "WeatherForecastWidget.generated.h"

class UGameClockSubsystem;
class UHorizontalBox;
class UPanelWidget;
class UTextBlock;
class UThemeBorder;
class UThemeIcon;
class UWeatherDayRowWidget;
class UWeatherForecastEntryWidget;
class UWeatherSubsystem;
struct FWeatherPeriod;
struct FWetSpell;

//날씨 사이트처럼 보이는 PC 일기예보 페이지. 지금 날씨, 비·눈 소식, 시간별 예보, 날짜별 표 순서로 놓음
//실제 기후 일정에서 읽으므로 항상 들어맞음(F2로 기후를 강제한 동안은 일정과 다름). 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UWeatherForecastWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UWeatherForecastWidget(const FObjectInitializer& ObjectInitializer);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Weather")
	TSubclassOf<UWeatherForecastEntryWidget> HourClass;

	UPROPERTY(EditDefaultsOnly, Category = "Weather")
	TSubclassOf<UWeatherDayRowWidget> DayRowClass;

	//시간별 예보의 칸 수와 간격
	UPROPERTY(EditDefaultsOnly, Category = "Weather", meta = (ClampMin = "1"))
	int32 HourSlots = 12;

	UPROPERTY(EditDefaultsOnly, Category = "Weather", meta = (ClampMin = "1", ClampMax = "24"))
	int32 HourStep = 2;

	//지금 날씨 카드의 바탕. 흰 글이 잘 읽히는 어두운 색으로 지정
	UPROPERTY(EditDefaultsOnly, Category = "Weather")
	TMap<EStreamWeather, FLinearColor> NowColors;

	//밤에 쓰는 바탕. 기후와 상관없이 같음
	UPROPERTY(EditDefaultsOnly, Category = "Weather")
	FLinearColor NightColor = FLinearColor(FColor(0x22, 0x33, 0x5C));

	//날짜와 계절
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SeasonText;

	//예보의 기준 시각
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TimeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> NowCard;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> NowIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NowText;

	//지금 날씨가 언제까지이고 그다음은 무엇인지
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NextText;

	//비·눈 소식
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> WetIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WetText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WetDetailText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SunriseText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SunsetText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> HourList;

	//첫 줄은 시간대 머리글
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> DayList;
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

	//칸을 다시 만들어야 하는 시각. 진행 중인 기후가 끝나거나 시간이 바뀔 때
	int32 RefreshMinutes = 0;
#pragma endregion

#pragma region "Private Functions"
	void Rebuild();

	void RefreshNow(TConstArrayView<FWeatherPeriod> Periods);
	void RefreshWet(TConstArrayView<FWeatherPeriod> Periods);
	void RefreshHours(TConstArrayView<FWeatherPeriod> Periods);
	void RefreshDays(TConstArrayView<FWeatherPeriod> Periods);

	void HandleMinuteStep(int32 TotalMinutes);

	//해가 뜨기 전이거나 진 뒤인지 여부
	bool IsNight(int32 TotalMinutes) const;

	//오늘, 내일, 모레, 그다음은 N일차
	FText FormatDay(int32 Day) const;

	FText FormatTime(int32 TotalMinutes) const;

	//비나 눈이 언제 그치는지, 바로 이어 다른 것이 내리면 무엇으로 바뀌는지. EndMinutes가 있을 때만 호출
	FText FormatWetEnd(const FWetSpell& Spell) const;
#pragma endregion
};
