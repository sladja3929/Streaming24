// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/GameClockSubsystem.h"
#include "Data/StreamTuningData.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogGameClockSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogGameClockSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UGameClockSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Tuning = UStreamTuningData::Get();
	RestoreTime(Tuning->NewGameStartHour * GameTime::MinutesPerHour);
}

bool UGameClockSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UGameClockSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bClockPaused || !GetWorld()->HasBegunPlay())
	{
		return;
	}

	//극단적인 배속에서도 한 프레임이 하루를 넘기지 않도록 제한. 긴 멈춤은 엔진이 DeltaTime을 0.4초로 제한 (MaxUndilatedFrameTime)
	const float SecondsPerMinute = FMath::Max(Tuning->RealSecondsPerGameHour, 0.1f) / GameTime::MinutesPerHour;
	const float Progress = FMath::Min(StepProgress + DeltaTime * TimeScale / SecondsPerMinute, static_cast<float>(GameTime::MinutesPerDay));
	const int32 Steps = FMath::FloorToInt32(Progress);

	StepProgress = Progress - Steps;
	AdvanceMinutes(Steps);
}

TStatId UGameClockSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGameClockSubsystem, STATGROUP_Tickables);
}

void UGameClockSubsystem::AdvanceMinutes(int32 Minutes)
{
	if (!ensureMsgf(!bStepping, TEXT("스텝 처리 중에는 시간을 진행할 수 없음")))
	{
		return;
	}

	TGuardValue<bool> SteppingGuard(bStepping, true);

	for (int32 Index = 0; Index < Minutes; ++Index)
	{
		++TotalMinutes;
		UpdatePhase();
		OnMinuteStep.Broadcast(TotalMinutes);
	}
}

bool UGameClockSubsystem::RestoreTime(int32 InTotalMinutes)
{
	if (!ensureMsgf(!bStepping, TEXT("스텝 처리 중에는 시각을 복원할 수 없음")))
	{
		return false;
	}

	TotalMinutes = FMath::Max(InTotalMinutes, 0);
	StepProgress = 0.f;
	UpdatePhase();
	return true;
}

void UGameClockSubsystem::SetTimeScale(float InTimeScale)
{
	TimeScale = FMath::Max(InTimeScale, 0.f);
}

FDayPhaseWeights UGameClockSubsystem::GetPhaseWeights() const
{
	return Tuning->PhaseSchedule.GetWeights(GetSmoothMinuteOfDay());
}

void UGameClockSubsystem::UpdatePhase()
{
	const EDayPhase NewPhase = Tuning->PhaseSchedule.GetPhase(GetMinuteOfDay());

	if (NewPhase == CurrentPhase)
	{
		return;
	}

	CurrentPhase = NewPhase;
	DEBUG_LOG(TEXT("구간 변경: %d일차 %02d:%02d %s"), GetDay(), GetHour(), GetMinute(), *UEnum::GetValueAsString(NewPhase));
	OnDayPhaseChanged.Broadcast(NewPhase);
}
