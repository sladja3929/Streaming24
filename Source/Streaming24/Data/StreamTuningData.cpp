// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/StreamTuningData.h"
#include "Data/StreamSettings.h"
#include "Misc/DataValidation.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamTuningData, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamTuningData, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

const UStreamTuningData* UStreamTuningData::Get()
{
	const TSoftObjectPtr<UStreamTuningData>& Asset = GetDefault<UStreamSettings>()->TuningData;

	if (const UStreamTuningData* Loaded = Asset.LoadSynchronous())
	{
		return Loaded;
	}

	static bool bWarned = false;

	if (!bWarned)
	{
		bWarned = true;
		DEBUG_LOG(TEXT("튜닝 데이터 에셋을 찾지 못해 클래스 기본값 사용: %s"), *Asset.ToString());
	}

	return GetDefault<UStreamTuningData>();
}

const FDayPhaseLook& UStreamTuningData::GetLook(EDayPhase Phase) const
{
	switch (Phase)
	{
	case EDayPhase::Morning:
		return MorningLook;
	case EDayPhase::Day:
		return DayLook;
	case EDayPhase::Evening:
		return EveningLook;
	default:
		return NightLook;
	}
}

FDayPhaseLook UStreamTuningData::GetBlendedLook(const FDayPhaseWeights& Weights) const
{
	FDayPhaseLook Result{ FLinearColor(0.f, 0.f, 0.f, 0.f), 0.f, 0.f, 0.f };

	for (int32 Index = 0; Index < static_cast<int32>(EDayPhase::Count); ++Index)
	{
		const EDayPhase Phase = static_cast<EDayPhase>(Index);
		const FDayPhaseLook& Look = GetLook(Phase);
		Result.LightColor += Look.LightColor * Weights[Phase];
		Result.LightIntensity += Look.LightIntensity * Weights[Phase];
		Result.SkyLightIntensity += Look.SkyLightIntensity * Weights[Phase];
		Result.FogDensity += Look.FogDensity * Weights[Phase];
	}

	return Result;
}

#if WITH_EDITOR
EDataValidationResult UStreamTuningData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!PhaseSchedule.IsValid())
	{
		Context.AddError(FText::FromString(TEXT("구간 시작 시각은 아침 < 낮 < 저녁 < 밤 순서여야 하고, 각 구간은 보간 시간보다 짧을 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	if (SunriseHour >= SunsetHour || SunsetHour > DuskEndHour)
	{
		Context.AddError(FText::FromString(TEXT("일출 < 일몰 <= 노을이 가시는 시각 순서여야 함")));
		Result = EDataValidationResult::Invalid;
	}

	if (Weather.BlockHours <= 0 || 24 % Weather.BlockHours != 0)
	{
		Context.AddError(FText::FromString(TEXT("기후를 정하는 간격은 24시간을 나누어떨어지게 해야 계절이 자정에 바뀜")));
		Result = EDataValidationResult::Invalid;
	}

	if (DrowsyHours >= MaxAwakeHours)
	{
		Context.AddError(FText::FromString(TEXT("졸음이 시작되는 시점은 깨어난 뒤여야 하므로 DrowsyHours는 MaxAwakeHours보다 짧아야 함")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif
