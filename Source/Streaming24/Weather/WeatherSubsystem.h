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
	virtual void Deinitialize() override;

	//시계에서 바로 계산하므로 1분 스텝 처리 중에 읽어도 항상 그 시각의 기후
	UFUNCTION(BlueprintPure, Category = "Weather")
	EStreamWeather GetWeather() const;

	UFUNCTION(BlueprintPure, Category = "Weather")
	EStreamSeason GetSeason() const;

	//예보처럼 지금이 아닌 시각의 계절
	EStreamSeason GetSeasonAt(int32 TotalMinutes) const;

	//화면 표현용. 스텝 사이 진행분까지 포함
	FWeatherWeights GetWeatherWeights() const;

	//규칙 계산용 비의 세기 (0~1). 분 단위 시각에서만 계산해 시간을 건너뛰어도 결과가 같음
	float GetRainStrength() const;

	//디버그로 비·눈의 세기를 강제했으면 그 값, 아니면 Amount. 내리지 않을 때는 강제하지 않음
	static float ApplyPrecipitationOverride(float Amount);

	//지금부터 Hours 시간 뒤까지의 예보. 첫 항목은 진행 중인 기후. 강제한 기후는 반영하지 않음
	TArray<FWeatherPeriod> GetForecast(int32 Hours) const;

	const FWeatherSurface& GetSurface() const { return Surface; }

	//추첨한 기후 대신 쓸 구간 지정. 진행에 저장되고 예보에도 나타남
	void SetScheduleOverrides(TArray<FWeatherPeriod> Overrides);

	//추첨 단위가 다음으로 바뀌는 시각. 이때 구간을 끝내면 평소 일정으로 자연스럽게 이어짐
	int32 GetNextBlockMinutes() const;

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

	FWeatherWeights GetWeightsAt(double TotalMinutes) const;

	void HandleMinuteStep(int32 TotalMinutes);
	void RefreshSchedule();

	void NotifyIfChanged();
#pragma endregion
};
