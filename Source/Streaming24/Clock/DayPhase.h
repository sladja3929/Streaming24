// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "DayPhase.generated.h"

//하루 4구간. 순서는 하루 중 시작 순서와 같음
UENUM(BlueprintType)
enum class EDayPhase : uint8
{
	Morning UMETA(DisplayName = "아침"),
	Day UMETA(DisplayName = "낮"),
	Evening UMETA(DisplayName = "저녁"),
	Night UMETA(DisplayName = "밤"),
	Count UMETA(Hidden)
};

namespace GameTime
{
	constexpr int32 MinutesPerHour = 60;
	constexpr int32 MinutesPerDay = 24 * MinutesPerHour;
}

//구간별 비중. 합은 항상 1이며 경계 근처에서만 두 구간이 섞임
struct FDayPhaseWeights
{
	TStaticArray<float, static_cast<uint32>(EDayPhase::Count)> Values{ InPlace, 0.f };

	float& operator[](EDayPhase Phase) { return Values[static_cast<uint32>(Phase)]; }
	float operator[](EDayPhase Phase) const { return Values[static_cast<uint32>(Phase)]; }
};

//구간 시작 시각표. 밤은 자정을 넘겨 다음 날 아침 시작까지 이어짐
USTRUCT(BlueprintType)
struct STREAMING24_API FDayPhaseSchedule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0", ClampMax = "24", Units = "Hours"))
	float MorningStartHour = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0", ClampMax = "24", Units = "Hours"))
	float DayStartHour = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0", ClampMax = "24", Units = "Hours"))
	float EveningStartHour = 17.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0", ClampMax = "24", Units = "Hours"))
	float NightStartHour = 21.f;

	//경계를 중심으로 앞뒤 구간을 섞는 전체 길이
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0", ClampMax = "120", Units = "Minutes"))
	float BlendMinutes = 60.f;

	//MinuteOfDay는 0 이상 1440 미만
	EDayPhase GetPhase(float MinuteOfDay) const;

	FDayPhaseWeights GetWeights(float MinuteOfDay) const;

	//시작 시각 순서와 구간 길이(보간 시간 이상) 확인
	bool IsValid() const;

private:
	float GetStartMinute(EDayPhase Phase) const;
};
