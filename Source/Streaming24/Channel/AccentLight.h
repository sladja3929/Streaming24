//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/DayPhaseMultipliers.h"
#include "AccentLight.generated.h"

class UPointLightComponent;
class UPrimitiveComponent;

//소품이 내는 작은 불빛 (촛불, 주크박스). 그림자는 드리우지 않음
USTRUCT(BlueprintType)
struct STREAMING24_API FAccentLight
{
	GENERATED_BODY()

	//0이면 불빛 없음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0"))
	float Intensity = 0.f;

	//소품 기준 위치
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	FLinearColor Color = FLinearColor(1.f, 0.45f, 0.16f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "1", Units = "cm"))
	float Radius = 250.f;

	//흔들리는 폭 (밝기에 대한 비율)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", ClampMax = "1"))
	float Flicker = 0.f;

	//불빛과 발광 재질에 함께 곱하는 시간대 배율. 햇빛이 실제보다 훨씬 약하게 잡혀 있어 밤 세기 그대로면 낮에 하얗게 뜸
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light")
	FDayPhaseMultipliers PhaseScale;

	//발광 재질이 밝기를 읽는 Custom Primitive Data 칸. M_DecorGlow, M_CandleFlame, M_JukeboxTube와 같음
	static constexpr int32 GlowDataIndex = 0;

	//모든 소품 불빛의 공통 설정. 컴포넌트를 만들 때 한 번 호출
	static void InitLight(UPointLightComponent& Light);

	//위치·색·범위 적용. 밝기는 GetLevel로 매 틱 정함
	void ApplyTo(UPointLightComponent& Light) const;

	//시간대와 흔들림을 반영한 밝기 비율. Time은 초
	float GetLevel(const UWorld* World, double Time) const;
};
