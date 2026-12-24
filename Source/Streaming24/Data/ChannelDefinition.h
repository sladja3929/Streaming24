// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Curves/CurveFloat.h"
#include "Data/ClipEventDefinition.h"
#include "Engine/DataAsset.h"
#include "Weather/StreamWeather.h"
#include "ChannelDefinition.generated.h"

class UChannelBehavior;
class UChannelMaterialDefinition;
struct FChannelState;

//구간별 배율 (시청자 수, 모닥불 불빛)
USTRUCT(BlueprintType)
struct STREAMING24_API FDayPhaseMultipliers
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Morning = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Day = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Evening = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Night = 1.f;

	//구간 경계에서는 두 구간 배율을 비중대로 섞음
	float Blend(const FDayPhaseWeights& Weights) const;
};

//기후별 시청자 배율
USTRUCT(BlueprintType)
struct STREAMING24_API FWeatherMultipliers
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Clear = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Cloudy = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Rain = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Snow = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Fog = 1.f;

	float Get(EStreamWeather Weather) const;
};

//줄어드는 게이지 하나의 정의
USTRUCT(BlueprintType)
struct STREAMING24_API FChannelGaugeDefinition
{
	GENERATED_BODY()

	FChannelGaugeDefinition();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gauge")
	FText DisplayName;

	//가득 찬 상태에서 비기까지 걸리는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gauge", meta = (ClampMin = "0.1", Units = "Hours"))
	float DrainHours = 6.f;

	//채널을 처음 열었을 때 채워진 비율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gauge", meta = (ClampMin = "0", ClampMax = "1"))
	float InitialRatio = 1.f;

	//남은 비율(0~1)에 대한 방송 품질(0~1). 높은 구간은 평탄, 낮은 구간에서 급하락
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gauge")
	FRuntimeFloatCurve QualityCurve;

	float GetDrainPerMinute() const;

	float GetQuality(float Ratio) const;
};

//채널 유형 하나의 정적 데이터. 업그레이드 등은 이후 단계에서 추가
UCLASS(BlueprintType)
class STREAMING24_API UChannelDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//저장 데이터와 연결하는 키. 출시 후 변경 금지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel")
	FName ChannelId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel")
	FText DisplayName;

	//새 게임부터 운영하는 채널 여부. false면 PC에서 장비를 사서 개설
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel")
	bool bOpenAtNewGame = false;

	//채널 고유 규칙. 비어 있으면 UChannelBehavior의 기본 규칙 사용
	UPROPERTY(EditAnywhere, Instanced, Category = "Channel")
	TObjectPtr<UChannelBehavior> Behavior;

	//저장 데이터와 순서로 연결됨. 출시 후 순서 변경 금지. 게이지가 없는 채널은 비워 둠
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gauge")
	TArray<FChannelGaugeDefinition> Gauges;

	//이 채널에서 쓰는 재료
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gauge")
	TArray<TObjectPtr<UChannelMaterialDefinition>> Materials;

	//구독자가 없어도 들어오는 기본 시청자
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Viewers", meta = (ClampMin = "0"))
	float BaseInflow = 20.f;

	//구독자 중 동시에 시청하는 비율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Viewers", meta = (ClampMin = "0", ClampMax = "1"))
	float SubscriberViewRatio = 0.1f;

	//시청자 1명이 게임 1시간 동안 늘리는 구독자
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Viewers", meta = (ClampMin = "0"))
	float SubscribersPerViewerHour = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Viewers")
	FDayPhaseMultipliers PhaseMultipliers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Viewers")
	FWeatherMultipliers WeatherMultipliers;

	//방송 화면에 잠깐 나타나 클립으로 저장할 수 있는 이벤트. 비어 있으면 이 채널에는 이벤트가 없음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (TitleProperty = "EventId"))
	TArray<FClipEventDefinition> ClipEvents;

	//조건이 맞는 이벤트가 항상 있을 때의 하루 평균 횟수. 최소 간격은 튜닝 데이터에서 지정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (ClampMin = "0"))
	float ClipEventsPerDay = 1.5f;
#pragma endregion

#pragma region "Public Functions"
	const UChannelBehavior& GetBehavior() const;

	//새 채널이거나 저장 뒤 게이지·재료 구성이 달라졌으면 정의에 맞춰 채움
	void PrepareState(FChannelState& State) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
