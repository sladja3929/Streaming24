//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordBehavior.h"
#include "Broadcast/StreamRoll.h"
#include "Clock/DayPhase.h"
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

namespace
{
	//클립 이벤트 추첨과 겹치지 않게 하는 용도 구분
	constexpr uint32 SkipSalt = 0x5c11b003;
}

void URecordBehavior::PrepareState(const UChannelDefinition& Definition, FChannelState& State) const
{
	FRecordDeckState& Deck = State.Record;
	const URecordDefinition* Record = FindLoadedRecord(Definition, State);

	if (Record)
	{
		//턴테이블에 있는 판은 항상 가진 판
		State.LoadedMaterialId = Record->MaterialId;
		State.MaterialStock.Add(Record->MaterialId, 1);
	}

	//재킷을 기록하지 않던 저장은 올린 판의 재킷을 세워 둔 것으로 봄
	if (!FindRecord(Definition, Deck.JacketId))
	{
		Deck.JacketId = Record ? Record->MaterialId : NAME_None;
	}
}

void URecordBehavior::AdvanceMinute(const FChannelContext& Context, FChannelState& State) const
{
	FRecordDeckState& Deck = State.Record;
	AddDust(Context, State);

	if (Deck.bEmpty)
	{
		++Deck.EmptyMinutes;
		return;
	}

	const URecordDefinition* Record = FindLoadedRecord(Context.Definition, State);

	if (!Record || !State.Gauges.IsValidIndex(Record->GaugeIndex) || State.Gauges[Record->GaugeIndex] <= 0.f)
	{
		return;
	}

	float& Gauge = State.Gauges[Record->GaugeIndex];
	const float Step = 1.f / GetSideMinutes(Context, *Record, Deck.bBackSide);
	Gauge -= Step;

	//나눗셈 오차로 1분 더 도는 것을 막음
	if (Gauge > Step * 0.5f)
	{
		AdvanceSkip(Context, State, *Record);
		return;
	}

	Gauge = 0.f;
	ClearSkip(Context, Deck);

	if (Context.Modifiers.bAutoFlip && !Deck.bAutoFlipped)
	{
		Deck.bAutoFlipped = true;
		Deck.bBackSide = !Deck.bBackSide;
		Gauge = 1.f;
	}
}

void URecordBehavior::AddDust(const FChannelContext& Context, FChannelState& State) const
{
	const float Step = 1.f / (FMath::Max(DustHours, 0.1f) * GameTime::MinutesPerHour);

	for (const UChannelMaterialDefinition* Material : Context.Definition.Materials)
	{
		if (!Cast<URecordDefinition>(Material) || State.MaterialStock.FindRef(Material->MaterialId) <= 0)
		{
			continue;
		}

		FRecordDust& Dust = State.Record.Dust.FindOrAdd(Material->MaterialId);
		Dust.Front = FMath::Min(Dust.Front + Step, 1.f);
		Dust.Back = FMath::Min(Dust.Back + Step, 1.f);
	}
}

void URecordBehavior::AdvanceSkip(const FChannelContext& Context, FChannelState& State, const URecordDefinition& Record) const
{
	FRecordDeckState& Deck = State.Record;

	if (Deck.bSkipping)
	{
		++Deck.SkipMinutes;
		return;
	}

	const float Dust = Deck.Dust.FindRef(Record.MaterialId).Get(Deck.bBackSide);

	if (Context.TotalMinutes < Deck.NextSkipMinutes || IsSafeWhileAsleep(Context, Dust))
	{
		return;
	}

	if (StreamRoll::Make(Context.Seed, Context.Definition.ChannelId, Context.TotalMinutes, SkipSalt) < GetSkipChance(Context, Dust))
	{
		StartSkip(Context, State);
	}
}

float URecordBehavior::GetSkipChance(const FChannelContext& Context, float Dust) const
{
	const float Clean = 1.f / (FMath::Max(CleanSkipHours, 0.1f) * GameTime::MinutesPerHour);
	const float Dirty = 1.f / (FMath::Max(DirtySkipHours, 0.1f) * GameTime::MinutesPerHour);
	return FMath::Lerp(Clean, Dirty, FMath::Clamp(Dust, 0.f, 1.f)) * Context.Modifiers.SkipChanceMultiplier;
}

bool URecordBehavior::IsSafeWhileAsleep(const FChannelContext& Context, float Dust) const
{
	if (!Context.IsAsleep())
	{
		return false;
	}

	//자는 동안 쌓인 먼지를 빼서 잠든 순간의 먼지로 판정
	const float DustMinutes = FMath::Max(DustHours, 0.1f) * GameTime::MinutesPerHour;
	const float Slept = Context.TotalMinutes - Context.SleepStartMinutes;
	//먼지는 1에서 멈추므로 다 쌓인 면은 잠든 순간의 값을 되짚을 수 없음
	return Dust < 1.f && Dust * DustMinutes - Slept <= SleepCleanHours * GameTime::MinutesPerHour + 0.5f;
}

void URecordBehavior::ClearSkip(const FChannelContext& Context, FRecordDeckState& Deck) const
{
	Deck.bSkipping = false;
	Deck.SkipMinutes = 0;
	Deck.NextSkipMinutes = Context.TotalMinutes + SkipGapMinutes;
}

bool URecordBehavior::IsMainOff(const FChannelContext& Context, const FChannelState& State) const
{
	return Super::IsMainOff(Context, State) || (State.Record.bEmpty && State.Record.EmptyMinutes >= EmptyGraceMinutes);
}

bool URecordBehavior::UseMaterial(const FChannelContext& Context, FChannelState& State, const UChannelMaterialDefinition& Material) const
{
	FRecordDeckState& Deck = State.Record;

	if (!State.Gauges.IsValidIndex(Material.GaugeIndex) || Material.RefillAmount <= 0.f || Deck.JacketId != Material.MaterialId)
	{
		return false;
	}

	State.Gauges[Material.GaugeIndex] = FMath::Min(Material.RefillAmount, 1.f);
	State.LoadedMaterialId = Material.MaterialId;
	Deck.bEmpty = false;
	Deck.EmptyMinutes = 0;
	Deck.bBackSide = false;
	Deck.bAutoFlipped = false;
	ClearSkip(Context, Deck);
	return true;
}

bool URecordBehavior::TakeOffRecord(FChannelState& State) const
{
	FRecordDeckState& Deck = State.Record;

	if (Deck.bEmpty || State.LoadedMaterialId.IsNone())
	{
		return false;
	}

	State.LoadedMaterialId = NAME_None;
	Deck.bEmpty = true;
	Deck.EmptyMinutes = 0;
	Deck.bSkipping = false;
	Deck.SkipMinutes = 0;
	return true;
}

bool URecordBehavior::StartSkip(const FChannelContext& Context, FChannelState& State) const
{
	FRecordDeckState& Deck = State.Record;

	if (Deck.bSkipping || Deck.bEmpty || IsMainOff(Context, State))
	{
		return false;
	}

	Deck.bSkipping = true;
	Deck.SkipMinutes = 0;
	return true;
}

bool URecordBehavior::FixSkip(const FChannelContext& Context, FChannelState& State) const
{
	if (!State.Record.bSkipping)
	{
		return false;
	}

	ClearSkip(Context, State.Record);
	return true;
}

float URecordBehavior::GetViewerMultiplier(const FChannelContext& Context, const FChannelState& State) const
{
	const URecordDefinition* Record = FindLoadedRecord(Context.Definition, State);

	if (!Record)
	{
		return 1.f;
	}

	const FRecordDeckState& Deck = State.Record;
	const float SkipRatio = Deck.bSkipping ? FMath::Min(static_cast<float>(Deck.SkipMinutes) / FMath::Max(SkipFallMinutes, 1), 1.f) : 0.f;
	return Record->PhaseMultipliers.Blend(Context.PhaseWeights) * Record->WeatherMultipliers.Get(Context.Weather) * FMath::Lerp(1.f, SkipViewerMultiplier, SkipRatio);
}

bool URecordBehavior::HasChoice(const FChannelContext& Context, const FChannelState& State, FName Choice) const
{
	//멈춘 판은 트는 중이 아님
	const URecordDefinition* Record = IsMainOff(Context, State) ? nullptr : FindLoadedRecord(Context.Definition, State);
	return Record && Record->MaterialId == Choice;
}

float URecordBehavior::GetSideMinutes(const FChannelContext& Context, const URecordDefinition& Record, bool bBackSide) const
{
	const float MusicSeconds = Record.GetMusicLength(bBackSide);

	if (MusicSeconds > 0.f)
	{
		return FMath::Max((LeadInSeconds + MusicSeconds + TailSeconds) * GameTime::MinutesPerHour / FMath::Max(Context.RealSecondsPerGameHour, 0.1f), 1.f);
	}

	const TArray<FChannelGaugeDefinition>& Gauges = Context.Definition.Gauges;
	const float DrainPerMinute = Gauges.IsValidIndex(Record.GaugeIndex) ? Gauges[Record.GaugeIndex].GetDrainPerMinute() : 1.f;
	return FMath::Max(Context.Modifiers.DrainTimeMultiplier / DrainPerMinute, 1.f);
}

float URecordBehavior::GetMusicSeconds(const URecordDefinition& Record, bool bBackSide, float Gauge) const
{
	return (1.f - Gauge) * (LeadInSeconds + Record.GetMusicLength(bBackSide) + TailSeconds) - LeadInSeconds;
}

const URecordDefinition* URecordBehavior::FindRecord(const UChannelDefinition& Definition, FName MaterialId)
{
	for (const UChannelMaterialDefinition* Material : Definition.Materials)
	{
		const URecordDefinition* Record = Cast<URecordDefinition>(Material);

		if (Record && Record->MaterialId == MaterialId)
		{
			return Record;
		}
	}

	return nullptr;
}

const URecordDefinition* URecordBehavior::FindLoadedRecord(const UChannelDefinition& Definition, const FChannelState& State)
{
	if (State.Record.bEmpty)
	{
		return nullptr;
	}

	if (const URecordDefinition* Record = FindRecord(Definition, State.LoadedMaterialId))
	{
		return Record;
	}

	for (const UChannelMaterialDefinition* Material : Definition.Materials)
	{
		if (const URecordDefinition* Record = Cast<URecordDefinition>(Material))
		{
			return Record;
		}
	}

	return nullptr;
}
