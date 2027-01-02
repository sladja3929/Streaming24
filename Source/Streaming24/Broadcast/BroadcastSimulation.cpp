// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Progress/ChannelState.h"
#include "Progress/ChannelTrend.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastSimulation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastSimulation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//이보다 가까우면 더 내려가지 않는 것으로 봄
	constexpr double FreshnessSettledRange = 0.01;

	//초반 유입 기간이 지났으면 1. 다시 연 채널은 LaunchScale만큼만 늘어남
	double GetLaunchMultiplier(const FChannelContext& Context, const FChannelState& State, double Multiplier)
	{
		return Context.TotalMinutes < State.LaunchEndMinutes ? FMath::Lerp(1.0, Multiplier, State.LaunchScale) : 1.0;
	}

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

double BroadcastSimulation::CalculateEstablishment(const UStreamTuningData& Tuning, double Subscribers)
{
	const double Squared = FMath::Square(FMath::Max(Subscribers, 0.0));
	return Squared / (Squared + FMath::Square(FMath::Max(Tuning.EstablishedSubscribers, 1.0)));
}

void BroadcastSimulation::RaiseFreshness(FChannelState& State, float Gain)
{
	State.Freshness = FMath::Clamp(State.Freshness + Gain, 0.0, 1.0);
}

double BroadcastSimulation::CalculateChannelInflow(const FChannelContext& Context, const FChannelState& State, bool bWithLaunch)
{
	const UChannelDefinition& Definition = Context.Definition;
	const double LaunchMultiplier = bWithLaunch ? GetLaunchMultiplier(Context, State, Definition.LaunchInflowMultiplier) : 1.0;
	const double FreshnessMultiplier = FMath::Lerp(static_cast<double>(Context.StaleInflowRatio), 1.0, State.Freshness);
	return FMath::Max((Definition.BaseInflow * LaunchMultiplier + Context.Modifiers.BaseInflowBonus) * FreshnessMultiplier + State.Subscribers * Definition.SubscriberViewRatio, 0.0);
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
	const double Establishment = CalculateEstablishment(Tuning, State.Subscribers);

	//튜토리얼에서는 클립과 업그레이드로 올릴 수 없으므로 내려가지 않음
	if (!Context.bScriptedEvents)
	{
		State.Freshness = Converge(State.Freshness, Establishment, Tuning.FreshnessHalfLifeHours * GameTime::MinutesPerHour);
	}

	switch (State.BroadcastState)
	{
	case EBroadcastState::Live:
	{
		const double Target = CalculateViewerTarget(Context, State).Viewers;
		State.Viewers = Converge(State.Viewers, Target, Target > State.Viewers ? Tuning.ViewerRiseHalfLifeMinutes : Tuning.ViewerFallHalfLifeMinutes);
		const double Cap = FMath::Max(Tuning.SubscriberCap + Tuning.SubscriberCapPerUpgrade * Context.Modifiers.UpgradeCount, 1.0);
		const double Growth = State.Viewers * Context.Definition.SubscribersPerViewerHour * GetLaunchMultiplier(Context, State, Context.Definition.LaunchSubscriberMultiplier)
			* State.Freshness * FMath::Max(1.0 - State.Subscribers / Cap, 0.0) / GameTime::MinutesPerHour;
		const double Churn = State.Subscribers * Tuning.StaleChurnPerDay * (1.0 - State.Freshness) * (1.0 - Establishment) / GameTime::MinutesPerDay;
		State.Subscribers = FMath::Max(State.Subscribers + Growth - Churn, 0.0);
		break;
	}
	case EBroadcastState::Accident:
		State.Viewers = Converge(State.Viewers, 0.0, Tuning.AccidentViewerHalfLifeMinutes);
		//자리를 잡은 채널일수록 사고 때 더 빨리 떠남
		State.Subscribers = Converge(State.Subscribers, 0.0, Tuning.AccidentSubscriberHalfLifeHours * GameTime::MinutesPerHour / (1.0 + Establishment));
		break;
	default:
		State.Viewers = 0.0;
		break;
	}

	State.RevenuePerHour = State.Viewers * Tuning.RevenuePerViewerHour;
	const double Revenue = State.RevenuePerHour / GameTime::MinutesPerHour;
	State.TotalRevenue += Revenue;
	ChannelTrend::RecordMinute(State, Revenue);

	return Revenue;
}

bool BroadcastSimulation::IsStale(const UStreamTuningData& Tuning, const FChannelState& State)
{
	return State.Freshness < Tuning.StaleNoticeFreshness;
}

bool BroadcastSimulation::IsGoingStale(const UStreamTuningData& Tuning, const FChannelState& State)
{
	return IsStale(Tuning, State) && State.Freshness > CalculateEstablishment(Tuning, State.Subscribers) + FreshnessSettledRange;
}
