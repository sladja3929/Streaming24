// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastSimulation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastSimulation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	double Converge(double Current, double Target, double HalfLifeMinutes)
	{
		return Target + (Current - Target) * BroadcastSimulation::GetKeepRatioPerMinute(HalfLifeMinutes);
	}
}

double BroadcastSimulation::GetKeepRatioPerMinute(double HalfLifeMinutes)
{
	return FMath::Pow(0.5, 1.0 / FMath::Max(HalfLifeMinutes, 1.0));
}

float BroadcastSimulation::CalculateQuality(const FChannelContext& Context, const FChannelState& State)
{
	const TArray<FChannelGaugeDefinition>& Gauges = Context.Definition.Gauges;
	float Quality = 1.f;

	for (int32 Index = 0; Index < FMath::Min(Gauges.Num(), State.Gauges.Num()); ++Index)
	{
		Quality = FMath::Min(Quality, Gauges[Index].GetQuality(State.Gauges[Index]));
	}

	return Quality;
}

double BroadcastSimulation::CalculateChannelInflow(const FChannelContext& Context, const FChannelState& State)
{
	const UChannelDefinition& Definition = Context.Definition;
	return FMath::Max(Definition.BaseInflow + Context.Modifiers.BaseInflowBonus + State.Subscribers * Definition.SubscriberViewRatio, 0.0);
}

FViewerTarget BroadcastSimulation::CalculateViewerTarget(const FChannelContext& Context, const FChannelState& State)
{
	const UChannelDefinition& Definition = Context.Definition;
	FViewerTarget Target;
	Target.Quality = CalculateQuality(Context, State);
	Target.Multiplier = Definition.PhaseMultipliers.Blend(Context.PhaseWeights) * Definition.WeatherMultipliers.Get(Context.Weather)
		* Definition.GetBehavior().GetViewerMultiplier(Context, State) * Context.Modifiers.ViewerMultiplier
		* Context.Modifiers.PhaseMultipliers.Blend(Context.PhaseWeights);
	Target.Viewers = (CalculateChannelInflow(Context, State) + State.ClipInflow) * Target.Multiplier * Target.Quality;
	return Target;
}

void BroadcastSimulation::SetBroadcasting(const FChannelContext& Context, FChannelState& State, bool bOn)
{
	if (!bOn)
	{
		State.BroadcastState = EBroadcastState::Offline;
		State.Viewers = 0.0;
		State.RevenuePerHour = 0.0;
		return;
	}

	if (State.BroadcastState == EBroadcastState::Offline)
	{
		State.BroadcastState = EBroadcastState::Live;
		RefreshBroadcastState(Context, State);
	}
}

void BroadcastSimulation::RefreshBroadcastState(const FChannelContext& Context, FChannelState& State)
{
	if (State.BroadcastState != EBroadcastState::Offline)
	{
		State.BroadcastState = Context.Definition.GetBehavior().IsMainOff(Context, State) ? EBroadcastState::Accident : EBroadcastState::Live;
	}
}

double BroadcastSimulation::AdvanceMinute(const FChannelContext& Context, const UStreamTuningData& Tuning, FChannelState& State)
{
	Context.Definition.GetBehavior().AdvanceMinute(Context, State);
	RefreshBroadcastState(Context, State);

	switch (State.BroadcastState)
	{
	case EBroadcastState::Live:
	{
		const double Target = CalculateViewerTarget(Context, State).Viewers;
		State.Viewers = Converge(State.Viewers, Target, Target > State.Viewers ? Tuning.ViewerRiseHalfLifeMinutes : Tuning.ViewerFallHalfLifeMinutes);
		State.Subscribers += State.Viewers * Context.Definition.SubscribersPerViewerHour / GameTime::MinutesPerHour;
		break;
	}
	case EBroadcastState::Accident:
		State.Viewers = Converge(State.Viewers, 0.0, Tuning.AccidentViewerHalfLifeMinutes);
		State.Subscribers = Converge(State.Subscribers, 0.0, Tuning.AccidentSubscriberHalfLifeHours * GameTime::MinutesPerHour);
		break;
	default:
		State.Viewers = 0.0;
		break;
	}

	State.RevenuePerHour = State.Viewers * Tuning.RevenuePerViewerHour;
	const double Revenue = State.RevenuePerHour / GameTime::MinutesPerHour;
	State.TotalRevenue += Revenue;
	return Revenue;
}
