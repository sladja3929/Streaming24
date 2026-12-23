// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/StreamWeather.h"
#include "Weather/WeatherSchedule.h"
#include "WeatherSubsystem.generated.h"

class UGameClockSubsystem;
class UStreamProgressSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeatherChanged, EStreamWeather, NewWeather);

//게임 시각에 해당하는 기후·계절·예보와 지면 상태 제공. 화면 표현은 AWeatherVisuals와 ADayNightController가 담당
UCLASS()
class STREAMING24_API UWeatherSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(BlueprintAssignable, Category = "Weather")
	FOnWeatherChanged OnWeatherChanged;

	//계절 강제나 로드로 앞으로의 일정이 통째로 바뀜. 지금 기후가 그대로여도 알림
	FSimpleMulticastDelegate OnScheduleChanged;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	//시계에서 바로 계산하므로 1분 스텝 처리 중에 읽어도 항상 그 시각의 기후
	UFUNCTION(BlueprintPure, Category = "Weather")
	EStreamWeather GetWeather() const;

	UFUNCTION(BlueprintPure, Category = "Weather")
	EStreamSeason GetSeason() const;

	//화면 표현용. 스텝 사이 진행분까지 포함
	FWeatherWeights GetWeatherWeights() const;

	//지금부터 Hours 시간 뒤까지의 예보. 첫 항목은 진행 중인 기후. 강제한 기후는 반영하지 않음
	TArray<FWeatherPeriod> GetForecast(int32 Hours) const;

	const FWeatherSurface& GetSurface() const { return Surface; }

	bool IsWeatherForced() const { return ForcedWeather.IsSet(); }

	//값을 비우면 원래 기후로 복귀
	void SetForcedWeather(TOptional<EStreamWeather> InWeather);

	bool IsSeasonForced() const { return ForcedSeason.IsSet(); }

	//예보를 포함한 모든 기후를 이 계절의 확률로 다시 계산. 값을 비우면 원래 계절로 복귀
	void SetForcedSeason(TOptional<EStreamSeason> InSeason);
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	FWeatherSurface Surface;

	//마지막으로 알린 기후
	EStreamWeather NotifiedWeather = EStreamWeather::Clear;

	TOptional<EStreamWeather> ForcedWeather;

	TOptional<EStreamSeason> ForcedSeason;
#pragma endregion

#pragma region "Private Functions"
	FWeatherSchedule MakeSchedule() const;

	void HandleMinuteStep(int32 TotalMinutes);
	void HandleProgressLoaded();

	void NotifyIfChanged();
#pragma endregion
};
