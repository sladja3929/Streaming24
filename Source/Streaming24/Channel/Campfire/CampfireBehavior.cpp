//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Campfire/CampfireBehavior.h"
#include "Algo/MinElement.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogCampfireBehavior, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogCampfireBehavior, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UCampfireBehavior::AdvanceMinute(const FChannelContext& Context, FChannelState& State) const
{
	if (IsOut(State))
	{
		//연료가 바닥난 채 불러온 저장도 꺼진 불로 기록
		PutOut(State);
		return;
	}

	Super::AdvanceMinute(Context, State);

	const float Fuel = GetFuel(State);
	FCampfireState& Fire = State.Campfire;
	const float Tolerance = FMath::Lerp(LowFireRainTolerance, FullFireRainTolerance, Fuel);
	const float SoakMinutes = FMath::Max(FMath::Lerp(LowFireSoakMinutes, FullFireSoakMinutes, Fuel), 1.f);
	Fire.Dampness = FMath::Clamp(Fire.Dampness + (Context.RainStrength - Tolerance) / SoakMinutes, 0.f, 1.f);

	if (Fuel <= 0.f || Fire.Dampness >= 1.f)
	{
		DEBUG_LOG(TEXT("%s 불이 꺼짐: 연료 %.0f%%, 젖음 %.0f%%, 비 세기 %.2f"), *State.ChannelId.ToString(), Fuel * 100.f, Fire.Dampness * 100.f, Context.RainStrength);
		PutOut(State);
	}
}

bool UCampfireBehavior::IsMainOff(const FChannelContext& Context, const FChannelState& State) const
{
	return IsOut(State);
}

bool UCampfireBehavior::Refill(const FChannelContext& Context, FChannelState& State, int32 GaugeIndex, float Amount) const
{
	const bool bWasOut = IsOut(State);

	if (!Super::Refill(Context, State, GaugeIndex, Amount))
	{
		return false;
	}

	//바닥난 연료를 채운 것만으로 다시 타지 않게 함
	State.Campfire.bOut = bWasOut;
	return true;
}

EIgniteBlock UCampfireBehavior::GetIgniteBlock(const FChannelContext& Context, const FChannelState& State) const
{
	if (!IsOut(State))
	{
		return EIgniteBlock::AlreadyLit;
	}

	if (GetFuel(State) <= 0.f)
	{
		return EIgniteBlock::NoFuel;
	}

	return Context.RainStrength > MaxIgniteRain ? EIgniteBlock::Rain : EIgniteBlock::None;
}

bool UCampfireBehavior::Ignite(const FChannelContext& Context, FChannelState& State) const
{
	if (GetIgniteBlock(Context, State) != EIgniteBlock::None)
	{
		return false;
	}

	State.Campfire = FCampfireState();
	return true;
}

bool UCampfireBehavior::PutOut(FChannelState& State)
{
	if (State.Campfire.bOut)
	{
		return false;
	}

	State.Campfire.bOut = true;
	State.Campfire.Dampness = 0.f;
	return true;
}

bool UCampfireBehavior::IsOut(const FChannelState& State)
{
	return State.Campfire.bOut || GetFuel(State) <= 0.f;
}

float UCampfireBehavior::GetFuel(const FChannelState& State)
{
	const float* Lowest = Algo::MinElement(State.Gauges);
	return Lowest ? *Lowest : 0.f;
}
