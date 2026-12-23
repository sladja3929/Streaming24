// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameClockSubsystem.generated.h"

class UStreamTuningData;

//TotalMinutes는 1일차 0시부터 누적한 게임 분
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMinuteStep, int32 /*TotalMinutes*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDayPhaseChanged, EDayPhase, NewPhase);

//게임 시각의 유일한 원본. 시뮬레이션은 틱이 아니라 1분 스텝(OnMinuteStep)에서만 진행
UCLASS()
class STREAMING24_API UGameClockSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//게임 1분마다 정확히 한 번 발행
	FOnMinuteStep OnMinuteStep;

	UPROPERTY(BlueprintAssignable, Category = "Clock")
	FOnDayPhaseChanged OnDayPhaseChanged;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	virtual void Tick(float DeltaTime) override;

	virtual TStatId GetStatId() const override;

	//지정한 분만큼 스텝을 즉시 진행. 수면·시각 이동도 평소와 같은 시뮬레이션을 거침
	void AdvanceMinutes(int32 Minutes);

	//저장 데이터 복원용. 스텝을 발행하지 않으며, 스텝 처리 중이면 거부하고 false 반환
	bool RestoreTime(int32 InTotalMinutes);

	UFUNCTION(BlueprintCallable, Category = "Clock")
	void SetClockPaused(bool bInPaused) { bClockPaused = bInPaused; }

	UFUNCTION(BlueprintPure, Category = "Clock")
	bool IsClockPaused() const { return bClockPaused; }

	//튜닝 데이터의 기본 속도에 곱하는 배율
	void SetTimeScale(float InTimeScale);

	float GetTimeScale() const { return TimeScale; }

	int32 GetTotalMinutes() const { return TotalMinutes; }

	//1일차부터 시작
	UFUNCTION(BlueprintPure, Category = "Clock")
	int32 GetDay() const { return TotalMinutes / GameTime::MinutesPerDay + 1; }

	UFUNCTION(BlueprintPure, Category = "Clock")
	int32 GetHour() const { return GetMinuteOfDay() / GameTime::MinutesPerHour; }

	UFUNCTION(BlueprintPure, Category = "Clock")
	int32 GetMinute() const { return TotalMinutes % GameTime::MinutesPerHour; }

	int32 GetMinuteOfDay() const { return TotalMinutes % GameTime::MinutesPerDay; }

	//스텝 사이 진행분까지 포함한 하루 중 분. 하늘처럼 부드럽게 움직이는 표현용
	float GetSmoothMinuteOfDay() const { return GetMinuteOfDay() + StepProgress; }

	//스텝 사이 진행분까지 포함한 전체 분
	double GetSmoothTotalMinutes() const { return static_cast<double>(TotalMinutes) + StepProgress; }

	UFUNCTION(BlueprintPure, Category = "Clock")
	EDayPhase GetPhase() const { return CurrentPhase; }

	FDayPhaseWeights GetPhaseWeights() const;

	const UStreamTuningData& GetTuning() const { return *Tuning; }
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	//에셋이 플레이 중 언로드되지 않도록 유지
	UPROPERTY(Transient)
	TObjectPtr<const UStreamTuningData> Tuning;

	int32 TotalMinutes = 0;

	//다음 스텝까지 진행한 비율 (0 이상 1 미만)
	float StepProgress = 0.f;

	float TimeScale = 1.f;

	bool bClockPaused = false;

	//스텝 처리 중 다시 진행을 요청하는 재귀 방지
	bool bStepping = false;

	EDayPhase CurrentPhase = EDayPhase::Morning;
#pragma endregion

#pragma region "Private Functions"
	void UpdatePhase();
#pragma endregion
};
