// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/ChannelDefinition.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Misc/DataValidation.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelDefinition, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelDefinition, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

FChannelGaugeDefinition::FChannelGaugeDefinition()
{
	FRichCurve* Curve = QualityCurve.GetRichCurve();
	Curve->AddKey(0.f, 0.f);
	Curve->AddKey(0.2f, 0.5f);
	Curve->AddKey(0.5f, 0.9f);
	Curve->AddKey(1.f, 1.f);
}

float FDayPhaseMultipliers::Blend(const FDayPhaseWeights& Weights) const
{
	return Morning * Weights[EDayPhase::Morning] + Day * Weights[EDayPhase::Day] + Evening * Weights[EDayPhase::Evening] + Night * Weights[EDayPhase::Night];
}

float FWeatherMultipliers::Get(EStreamWeather Weather) const
{
	switch (Weather)
	{
	case EStreamWeather::Cloudy:
		return Cloudy;
	case EStreamWeather::Rain:
		return Rain;
	case EStreamWeather::Snow:
		return Snow;
	case EStreamWeather::Fog:
		return Fog;
	default:
		return Clear;
	}
}

float FChannelGaugeDefinition::GetDrainPerMinute() const
{
	return 1.f / (FMath::Max(DrainHours, 0.1f) * GameTime::MinutesPerHour);
}

float FChannelGaugeDefinition::GetQuality(float Ratio) const
{
	return FMath::Clamp(QualityCurve.GetRichCurveConst()->Eval(Ratio, 1.f), 0.f, 1.f);
}

const UChannelBehavior& UChannelDefinition::GetBehavior() const
{
	return Behavior ? *Behavior : *GetDefault<UChannelBehavior>();
}

void UChannelDefinition::PrepareState(FChannelState& State) const
{
	const int32 SavedCount = State.Gauges.Num();
	State.Gauges.SetNum(Gauges.Num());

	for (int32 Index = SavedCount; Index < Gauges.Num(); ++Index)
	{
		State.Gauges[Index] = Gauges[Index].InitialRatio;
	}

	for (const UChannelMaterialDefinition* Material : Materials)
	{
		if (Material && !State.MaterialStock.Contains(Material->MaterialId))
		{
			State.MaterialStock.Add(Material->MaterialId, Material->InitialStock);
		}
	}
}

#if WITH_EDITOR
EDataValidationResult UChannelDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (ChannelId.IsNone())
	{
		Context.AddError(FText::FromString(TEXT("ChannelId가 비어 있으면 진행 상태를 저장할 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	TSet<FName> MaterialIds;

	for (const UChannelMaterialDefinition* Material : Materials)
	{
		if (!Material)
		{
			Context.AddError(FText::FromString(TEXT("Materials에 빈 항목이 있음")));
			Result = EDataValidationResult::Invalid;
			continue;
		}

		bool bDuplicated = false;
		MaterialIds.Add(Material->MaterialId, &bDuplicated);

		if (bDuplicated)
		{
			Context.AddError(FText::FromString(TEXT("Materials에 MaterialId가 같은 재료가 있음")));
			Result = EDataValidationResult::Invalid;
		}

		if (!Gauges.IsValidIndex(Material->GaugeIndex))
		{
			Context.AddError(FText::FromString(TEXT("재료의 GaugeIndex에 해당하는 게이지가 없음")));
			Result = EDataValidationResult::Invalid;
		}
	}

	return Result;
}
#endif
