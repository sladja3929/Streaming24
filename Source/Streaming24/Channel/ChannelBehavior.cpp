// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelBehavior, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelBehavior, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UChannelBehavior::PrepareState(const UChannelDefinition& Definition, FChannelState& State) const
{
}

void UChannelBehavior::AdvanceMinute(const FChannelContext& Context, FChannelState& State) const
{
	const TArray<FChannelGaugeDefinition>& Gauges = Context.Definition.Gauges;
	const float DrainTimeMultiplier = FMath::Max(Context.Modifiers.DrainTimeMultiplier, UE_KINDA_SMALL_NUMBER);

	for (int32 Index = 0; Index < FMath::Min(Gauges.Num(), State.Gauges.Num()); ++Index)
	{
		State.Gauges[Index] = FMath::Max(State.Gauges[Index] - Gauges[Index].GetDrainPerMinute() / DrainTimeMultiplier, 0.f);
	}
}

bool UChannelBehavior::IsMainOff(const FChannelContext& Context, const FChannelState& State) const
{
	return State.Gauges.ContainsByPredicate([](float Gauge) { return Gauge <= 0.f; });
}

bool UChannelBehavior::Refill(const FChannelContext& Context, FChannelState& State, int32 GaugeIndex, float Amount) const
{
	if (!State.Gauges.IsValidIndex(GaugeIndex) || Amount <= 0.f || State.Gauges[GaugeIndex] >= 1.f)
	{
		return false;
	}

	State.Gauges[GaugeIndex] = FMath::Min(State.Gauges[GaugeIndex] + Amount, 1.f);
	return true;
}

bool UChannelBehavior::UseMaterial(const FChannelContext& Context, FChannelState& State, const UChannelMaterialDefinition& Material) const
{
	return Refill(Context, State, Material.GaugeIndex, Material.RefillAmount);
}

float UChannelBehavior::GetViewerMultiplier(const FChannelContext& Context, const FChannelState& State) const
{
	return 1.f;
}

bool UChannelBehavior::HasChoice(const FChannelContext& Context, const FChannelState& State, FName Choice) const
{
	return false;
}

int32 UChannelBehavior::GetStatusCount(const FChannelContext& Context, const FChannelState& State, FName Status) const
{
	return 0;
}
