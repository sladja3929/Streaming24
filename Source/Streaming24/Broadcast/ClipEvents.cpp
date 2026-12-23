// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/ClipEvents.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/ClipEventDefinition.h"
#include "Misc/Crc.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogClipEvents, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogClipEvents, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//같은 시각에도 서로 무관한 값을 쓰기 위한 용도 구분
	constexpr uint32 StartSalt = 0x5c11b001;
	constexpr uint32 PickSalt = 0x5c11b002;

	//이보다 작은 보너스는 시청자 수에 드러나지 않으므로 0으로 정리
	constexpr double MinClipInflow = 0.01;

	//이웃한 입력도 서로 무관한 값이 되도록 비트를 섞음 (MurmurHash3 finalizer)
	uint32 MixBits(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x85ebca6b;
		Value ^= Value >> 13;
		Value *= 0xc2b2ae35;
		Value ^= Value >> 16;
		return Value;
	}

	//0 이상 1 미만. FName 해시는 실행마다 달라지므로 채널은 글자로 구분하고, FName처럼 대소문자는 무시
	float MakeRoll(int32 Seed, FName ChannelId, int32 TotalMinutes, uint32 Salt)
	{
		const uint32 Channel = FCrc::StrCrc32(*ChannelId.ToString().ToLower());
		//용도를 시각과 바로 XOR하면 가까운 시각의 다른 용도와 값이 겹치므로 따로 섞음
		const uint32 Hash = MixBits(static_cast<uint32>(Seed) ^ MixBits(Channel ^ MixBits(Salt ^ MixBits(static_cast<uint32>(TotalMinutes)))));
		return static_cast<float>(Hash >> 8) / static_cast<float>(1 << 24);
	}

	template <typename ValueType>
	bool AllowsValue(const TArray<ValueType>& Allowed, ValueType Value)
	{
		return Allowed.IsEmpty() || Allowed.Contains(Value);
	}
}

const FClipEventDefinition* ClipEvents::FindEvent(const UChannelDefinition& Definition, FName EventId)
{
	return EventId.IsNone() ? nullptr : Definition.ClipEvents.FindByPredicate([EventId](const FClipEventDefinition& Event) { return Event.EventId == EventId; });
}

bool ClipEvents::MeetsConditions(const FClipEventDefinition& Event, const FChannelContext& Context, const FChannelState& State)
{
	if (!AllowsValue(Event.Phases, Context.Phase) || !AllowsValue(Event.Weathers, Context.Weather) || !AllowsValue(Event.Seasons, Context.Season))
	{
		return false;
	}

	const UChannelBehavior& Behavior = Context.Definition.GetBehavior();
	return Event.Choices.IsEmpty() || Event.Choices.ContainsByPredicate([&](FName Choice) { return Behavior.HasChoice(Context, State, Choice); });
}

float ClipEvents::GetStartChance(float EventsPerDay, float MinGapHours)
{
	if (EventsPerDay <= 0.f)
	{
		return 0.f;
	}

	const float WaitMinutes = GameTime::MinutesPerDay / EventsPerDay - MinGapHours * GameTime::MinutesPerHour;
	return 1.f / FMath::Max(WaitMinutes, 1.f);
}

const FClipEventDefinition* ClipEvents::Pick(const FChannelContext& Context, const FChannelState& State, float Roll)
{
	TArray<const FClipEventDefinition*, TInlineAllocator<16>> Candidates;
	float TotalWeight = 0.f;

	for (const FClipEventDefinition& Event : Context.Definition.ClipEvents)
	{
		if (!Event.EventId.IsNone() && Event.Weight > 0.f && MeetsConditions(Event, Context, State))
		{
			Candidates.Add(&Event);
			TotalWeight += Event.Weight;
		}
	}

	float Remaining = Roll * TotalWeight;

	for (const FClipEventDefinition* Event : Candidates)
	{
		Remaining -= Event->Weight;

		if (Remaining < 0.f)
		{
			return Event;
		}
	}

	//부동소수점 오차로 남은 경우 마지막 후보
	return Candidates.IsEmpty() ? nullptr : Candidates.Last();
}

void ClipEvents::Start(const FClipEventDefinition& Event, const FClipTuning& Tuning, int32 TotalMinutes, FChannelState& State)
{
	State.ActiveClipEvent.EventId = Event.EventId;
	State.ActiveClipEvent.EndMinutes = TotalMinutes + FMath::Max(Event.DurationMinutes, 1);
	State.ActiveClipEvent.bSaved = false;
	State.NextClipEventMinutes = TotalMinutes + FMath::RoundToInt32(Tuning.MinGapHours * GameTime::MinutesPerHour);
}

void ClipEvents::AdvanceMinute(const FChannelContext& Context, const FClipTuning& Tuning, int32 Seed, FChannelState& State)
{
	State.ClipInflow *= BroadcastSimulation::GetKeepRatioPerMinute(Tuning.InflowHalfLifeHours * GameTime::MinutesPerHour);

	if (State.ClipInflow < MinClipInflow)
	{
		State.ClipInflow = 0.0;
	}

	const UChannelDefinition& Definition = Context.Definition;

	if (State.ActiveClipEvent.IsActive())
	{
		//저장 뒤 정의에서 지워진 이벤트도 함께 정리
		if (Context.TotalMinutes < State.ActiveClipEvent.EndMinutes && FindEvent(Definition, State.ActiveClipEvent.EventId))
		{
			return;
		}

		State.ActiveClipEvent = FActiveClipEvent();
	}

	if (State.BroadcastState != EBroadcastState::Live || Context.TotalMinutes < State.NextClipEventMinutes)
	{
		return;
	}

	if (MakeRoll(Seed, Definition.ChannelId, Context.TotalMinutes, StartSalt) >= GetStartChance(Definition.ClipEventsPerDay, Tuning.MinGapHours))
	{
		return;
	}

	if (const FClipEventDefinition* Event = Pick(Context, State, MakeRoll(Seed, Definition.ChannelId, Context.TotalMinutes, PickSalt)))
	{
		Start(*Event, Tuning, Context.TotalMinutes, State);
	}
}

EClipResult ClipEvents::Save(const FChannelContext& Context, const FClipTuning& Tuning, FChannelState& State)
{
	if (State.BroadcastState == EBroadcastState::Offline)
	{
		return EClipResult::Offline;
	}

	const FClipEventDefinition* Event = FindEvent(Context.Definition, State.ActiveClipEvent.EventId);

	if (!Event)
	{
		return EClipResult::NoEvent;
	}

	if (State.ActiveClipEvent.bSaved)
	{
		return EClipResult::AlreadySaved;
	}

	State.ActiveClipEvent.bSaved = true;
	++State.ClipCounts.FindOrAdd(Event->EventId);
	//앞선 클립의 보너스를 기준에서 빼 보너스가 보너스를 키우지 않게 함
	State.ClipInflow += BroadcastSimulation::CalculateChannelInflow(Context, State) * Tuning.GetInflowRatio(Event->Rarity);
	return EClipResult::Saved;
}
