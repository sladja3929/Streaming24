//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "DayPhaseMultipliers.generated.h"

//구간별 배율 (시청자 수, 조명 밝기)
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
	float Blend(const FDayPhaseWeights& Weights) const
	{
		return Morning * Weights[EDayPhase::Morning] + Day * Weights[EDayPhase::Day] + Evening * Weights[EDayPhase::Evening] + Night * Weights[EDayPhase::Night];
	}

	//구간마다 곱함
	void Combine(const FDayPhaseMultipliers& Other)
	{
		Morning *= Other.Morning;
		Day *= Other.Day;
		Evening *= Other.Evening;
		Night *= Other.Night;
	}
};
