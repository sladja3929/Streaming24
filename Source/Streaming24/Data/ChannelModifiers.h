// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/DayPhaseMultipliers.h"
#include "ChannelModifiers.generated.h"

//업그레이드·꾸미기가 채널 하나에 주는 보정. 기본값은 효과 없음
USTRUCT(BlueprintType)
struct STREAMING24_API FChannelModifiers
{
	GENERATED_BODY()

	//게이지가 비기까지 걸리는 시간 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier", meta = (ClampMin = "0.1"))
	float DrainTimeMultiplier = 1.f;

	//보충 행동에 걸리는 시간 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier", meta = (ClampMin = "0"))
	float RefillTimeMultiplier = 1.f;

	//목표 시청자 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier", meta = (ClampMin = "0"))
	float ViewerMultiplier = 1.f;

	//기본 유입에 더하는 시청자
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier")
	float BaseInflowBonus = 0.f;

	//시간대별 목표 시청자 배율. 채널의 시간대 곡선에 곱함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier")
	FDayPhaseMultipliers PhaseMultipliers;

	//레코드판이 튈 확률 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier|Record", meta = (ClampMin = "0"))
	float SkipChanceMultiplier = 1.f;

	//레코드판의 한 면이 끝나면 기계가 반대 면으로 뒤집음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier|Record")
	bool bAutoFlip = false;

	//배율은 곱하고 유입은 더함
	void Combine(const FChannelModifiers& Other)
	{
		DrainTimeMultiplier *= Other.DrainTimeMultiplier;
		RefillTimeMultiplier *= Other.RefillTimeMultiplier;
		ViewerMultiplier *= Other.ViewerMultiplier;
		BaseInflowBonus += Other.BaseInflowBonus;
		PhaseMultipliers.Combine(Other.PhaseMultipliers);
		SkipChanceMultiplier *= Other.SkipChanceMultiplier;
		bAutoFlip |= Other.bAutoFlip;
	}
};
