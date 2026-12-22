// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WeatherSubsystem.generated.h"

UENUM(BlueprintType)
enum class EStreamWeather : uint8
{
	Clear UMETA(DisplayName = "맑음"),
	Cloudy UMETA(DisplayName = "흐림"),
	Rain UMETA(DisplayName = "비"),
	Snow UMETA(DisplayName = "눈"),
	Fog UMETA(DisplayName = "안개")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWeatherChanged, EStreamWeather, NewWeather);

//현재 기후 보관과 강제 변경만 담당. 계절별 전환·예보·시각 표현은 2-5에서 추가
UCLASS()
class STREAMING24_API UWeatherSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(BlueprintAssignable, Category = "Weather")
	FOnWeatherChanged OnWeatherChanged;
#pragma endregion

#pragma region "Public Functions"
	UFUNCTION(BlueprintPure, Category = "Weather")
	EStreamWeather GetWeather() const { return ForcedWeather.Get(ScheduledWeather); }

	bool IsWeatherForced() const { return ForcedWeather.IsSet(); }

	//값을 비우면 원래 기후로 복귀
	void SetForcedWeather(TOptional<EStreamWeather> InWeather);
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	EStreamWeather ScheduledWeather = EStreamWeather::Clear;

	TOptional<EStreamWeather> ForcedWeather;
#pragma endregion
};
