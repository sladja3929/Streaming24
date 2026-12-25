// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/ChannelDefinition.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Data/StreamTuningData.h"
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
		if (!Material)
		{
			continue;
		}

		if (int32* Stock = State.MaterialStock.Find(Material->MaterialId))
		{
			//처음부터 가진 재료를 소모품이던 때 다 쓴 저장도 다시 가진 상태로 맞춤
			*Stock = Material->bReusable ? FMath::Clamp(FMath::Max(*Stock, Material->InitialStock), 0, 1) : *Stock;
		}
		else
		{
			State.MaterialStock.Add(Material->MaterialId, Material->bReusable ? FMath::Min(Material->InitialStock, 1) : Material->InitialStock);
		}
	}

	GetBehavior().PrepareState(*this, State);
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

	TSet<FName> EventIds;

	for (const FClipEventDefinition& Event : ClipEvents)
	{
		bool bDuplicated = false;
		EventIds.Add(Event.EventId, &bDuplicated);

		if (Event.EventId.IsNone() || bDuplicated)
		{
			Context.AddError(FText::FromString(TEXT("ClipEvents의 EventId가 비어 있거나 겹침")));
			Result = EDataValidationResult::Invalid;
		}

		if (Event.Weight <= 0.f)
		{
			Context.AddWarning(FText::FromString(FString::Printf(TEXT("클립 이벤트 %s의 Weight가 0이라 뽑히지 않음"), *Event.EventId.ToString())));
		}

		if (!Event.ActorClass)
		{
			Context.AddWarning(FText::FromString(FString::Printf(TEXT("클립 이벤트 %s에 연출 액터가 없어 화면에 아무것도 나타나지 않음"), *Event.EventId.ToString())));
		}
	}

	if (!ClipEvents.IsEmpty() && ClipEventsPerDay * UStreamTuningData::Get()->Clip.MinGapHours > 24.f)
	{
		Context.AddWarning(FText::FromString(TEXT("ClipEventsPerDay가 튜닝 데이터의 최소 간격으로 낼 수 있는 횟수보다 많음")));
	}

	return Result;
}
#endif
