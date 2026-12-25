//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordBehavior, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordBehavior, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void URecordBehavior::PrepareState(const UChannelDefinition& Definition, FChannelState& State) const
{
	if (!State.LoadedMaterialId.IsNone())
	{
		return;
	}

	if (const URecordDefinition* Record = FindLoadedRecord(Definition, State))
	{
		State.LoadedMaterialId = Record->MaterialId;
	}
}

bool URecordBehavior::UseMaterial(const FChannelContext& Context, FChannelState& State, const UChannelMaterialDefinition& Material) const
{
	if (!State.Gauges.IsValidIndex(Material.GaugeIndex) || Material.RefillAmount <= 0.f)
	{
		return false;
	}

	float& Gauge = State.Gauges[Material.GaugeIndex];

	//같은 장르는 재생 시간이 많이 남았으면 거부. 다른 장르로는 언제든 바꿀 수 있음
	if (FindLoadedRecord(Context.Definition, State) == &Material && Gauge > Material.RefillAmount * ReplayLimit)
	{
		return false;
	}

	Gauge = FMath::Min(Material.RefillAmount, 1.f);
	State.LoadedMaterialId = Material.MaterialId;
	return true;
}

float URecordBehavior::GetViewerMultiplier(const FChannelContext& Context, const FChannelState& State) const
{
	const URecordDefinition* Record = FindLoadedRecord(Context.Definition, State);
	return Record ? Record->PhaseMultipliers.Blend(Context.PhaseWeights) * Record->WeatherMultipliers.Get(Context.Weather) : 1.f;
}

bool URecordBehavior::HasChoice(const FChannelContext& Context, const FChannelState& State, FName Choice) const
{
	//멈춘 판은 트는 중이 아님
	const URecordDefinition* Record = IsMainOff(Context, State) ? nullptr : FindLoadedRecord(Context.Definition, State);
	return Record && Record->MaterialId == Choice;
}

const URecordDefinition* URecordBehavior::FindLoadedRecord(const UChannelDefinition& Definition, const FChannelState& State)
{
	const URecordDefinition* First = nullptr;

	for (const UChannelMaterialDefinition* Material : Definition.Materials)
	{
		const URecordDefinition* Record = Cast<URecordDefinition>(Material);

		if (Record && Record->MaterialId == State.LoadedMaterialId)
		{
			return Record;
		}

		if (!First)
		{
			First = Record;
		}
	}

	return First;
}
