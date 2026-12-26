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

	//기계가 스스로 면이나 판을 바꾸는 연출에 걸리는 현실 시간. 그만큼 첫 곡이 늦게 시작함. 여럿이면 가장 짧은 것을 쓰고, 0이면 정하지 않음
	//스테이션의 톤암·플래터·판 교체 속도나 FRecordFlipper의 시간을 늘리면 함께 늘려야 함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier|Record", meta = (ClampMin = "0", Units = "s"))
	float SideChangeSeconds = 0.f;

	//재킷을 세우고 판을 넣어 둘 수 있는 자리 수. 여럿이면 가장 많은 것을 씀
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier|Record", meta = (ClampMin = "1"))
	int32 RecordSlots = 1;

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
		RecordSlots = FMath::Max(RecordSlots, Other.RecordSlots);

		if (Other.SideChangeSeconds > 0.f)
		{
			SideChangeSeconds = SideChangeSeconds > 0.f ? FMath::Min(SideChangeSeconds, Other.SideChangeSeconds) : Other.SideChangeSeconds;
		}
	}
};
