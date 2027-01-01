//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordBehavior.h"
#include "Algo/Count.h"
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

	//첫 판을 직접 올리게 하고, 그전에 방송을 켜면 바로 방송 사고
	if (Deck.Slots.IsEmpty() && State.LoadedMaterialId.IsNone() && !Deck.bEmpty)
	{
		Deck.bEmpty = true;
		Deck.EmptyMinutes = EmptyGraceMinutes;

		const auto IsRecord = [](const UChannelMaterialDefinition* Material) { return Material && Material->IsA<URecordDefinition>(); };
		const bool bHasRecord = Definition.Materials.ContainsByPredicate([&State, IsRecord](const UChannelMaterialDefinition* Material) { return IsRecord(Material) && State.MaterialStock.FindRef(Material->MaterialId) > 0; });
		const TObjectPtr<UChannelMaterialDefinition>* First = Definition.Materials.FindByPredicate(IsRecord);

		//처음부터 가진 판이 없는 데이터에서도 틀 것이 있게 함
		if (!bHasRecord && First)
		{
			State.MaterialStock.Add((*First)->MaterialId, 1);
		}
	}

	const URecordDefinition* Record = FindLoadedRecord(Definition, State);

	if (Record)
	{
		//턴테이블에 있는 판은 항상 가진 판
		State.LoadedMaterialId = Record->MaterialId;
		State.MaterialStock.Add(Record->MaterialId, 1);
	}

	if (Deck.Slots.IsEmpty())
	{
		Deck.Slots.AddDefaulted();
	}

	Deck.PlaySlot = FMath::Clamp(Deck.PlaySlot, 0, Deck.Slots.Num() - 1);

	for (FRecordSlot& Slot : Deck.Slots)
	{
		//없어진 장르는 비움
		Slot.JacketId = FindRecord(Definition, Slot.JacketId) ? Slot.JacketId : NAME_None;
		Slot.DiscId = FindRecord(Definition, Slot.DiscId) ? Slot.DiscId : NAME_None;

		if (!Slot.DiscId.IsNone())
		{
			State.MaterialStock.Add(Slot.DiscId, 1);
			Slot.JacketId = Slot.JacketId.IsNone() ? Slot.DiscId : Slot.JacketId;
		}
	}

	if (!Record || Deck.Slots[Deck.PlaySlot].DiscId == Record->MaterialId)
	{
		return;
	}

	//자리를 기록하지 않던 저장과 새 게임은 올린 판이 첫 자리에 있고 그 재킷을 세워 둔 것으로 봄
	const int32 Found = FindDiscSlot(Deck, Record->MaterialId);
	Deck.PlaySlot = Found == INDEX_NONE ? Deck.PlaySlot : Found;
	FRecordSlot& Slot = Deck.Slots[Deck.PlaySlot];
	Slot.DiscId = Record->MaterialId;

	if (Slot.JacketId.IsNone())
	{
		//같은 재킷이 다른 자리에 서 있었으면 이 자리로 옮김
		const int32 Standing = FindJacketSlot(Deck, Record->MaterialId);

		if (Standing != INDEX_NONE)
		{
			Deck.Slots[Standing].JacketId = Deck.Slots[Standing].DiscId;
		}

		Slot.JacketId = Record->MaterialId;
	}

	Slot.bPlayed = State.Gauges.IsValidIndex(Record->GaugeIndex) && State.Gauges[Record->GaugeIndex] <= 0.f;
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
	const float Step = 1.f / GetSideMinutes(Context, *Record, Deck);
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
		Deck.ExtraLeadSeconds = Context.Modifiers.SideChangeSeconds;
		Gauge = 1.f;
		return;
	}

	if (Deck.Slots.IsValidIndex(Deck.PlaySlot))
	{
		FRecordSlot& Slot = Deck.Slots[Deck.PlaySlot];
		Slot.bPlayed = true;
		Slot.bBackSide = Deck.bBackSide;
	}

	LoadNextSlot(Context, State);
}

void URecordBehavior::LoadSlot(const FChannelContext& Context, FChannelState& State, int32 Slot, float Gauge) const
{
	FRecordDeckState& Deck = State.Record;
	FRecordSlot& Loaded = Deck.Slots[Slot];
	const URecordDefinition* Record = FindRecord(Context.Definition, Loaded.DiscId);
	State.LoadedMaterialId = Loaded.DiscId;

	if (Record && State.Gauges.IsValidIndex(Record->GaugeIndex))
	{
		State.Gauges[Record->GaugeIndex] = Gauge;
	}

	Loaded.bPlayed = false;
	Deck.PlaySlot = Slot;
	Deck.bEmpty = false;
	Deck.EmptyMinutes = 0;
	Deck.bBackSide = Loaded.bBackSide;
	Deck.bAutoFlipped = false;
	Deck.ExtraLeadSeconds = 0.f;
	ClearSkip(Context, Deck);
}

bool URecordBehavior::LoadNextSlot(const FChannelContext& Context, FChannelState& State) const
{
	FRecordDeckState& Deck = State.Record;

	for (int32 Offset = 1; Offset < Deck.Slots.Num(); ++Offset)
	{
		const int32 Index = (Deck.PlaySlot + Offset) % Deck.Slots.Num();
		const FRecordSlot& Slot = Deck.Slots[Index];

		if (!Slot.DiscId.IsNone() && !Slot.bPlayed)
		{
			LoadSlot(Context, State, Index, 1.f);
			Deck.ExtraLeadSeconds = Context.Modifiers.SideChangeSeconds;
			return true;
		}
	}

	return false;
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

	if (Context.bScriptedEvents || Context.TotalMinutes < Deck.NextSkipMinutes || IsSafeWhileAsleep(Context, Dust))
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

	if (!State.Gauges.IsValidIndex(Material.GaugeIndex) || Material.RefillAmount <= 0.f)
	{
		return false;
	}

	const int32 Index = FindJacketSlot(Deck, Material.MaterialId);

	if (Index == INDEX_NONE)
	{
		return false;
	}

	FRecordSlot& Slot = Deck.Slots[Index];
	Slot.DiscId = Material.MaterialId;
	Slot.bBackSide = false;
	Slot.bPlayed = false;

	if (Deck.bEmpty || Deck.PlaySlot == Index || State.Gauges[Material.GaugeIndex] <= 0.f)
	{
		LoadSlot(Context, State, Index, FMath::Min(Material.RefillAmount, 1.f));
	}

	return true;
}

bool URecordBehavior::TakeOffRecord(const FChannelContext& Context, FChannelState& State, int32 Slot) const
{
	FRecordDeckState& Deck = State.Record;

	if (!Deck.Slots.IsValidIndex(Slot) || Deck.Slots[Slot].DiscId.IsNone())
	{
		return false;
	}

	Deck.Slots[Slot].DiscId = NAME_None;
	Deck.Slots[Slot].bPlayed = false;

	if (!IsPlaySlot(Deck, Slot))
	{
		return true;
	}

	State.LoadedMaterialId = NAME_None;
	Deck.bEmpty = true;
	Deck.EmptyMinutes = 0;
	Deck.bSkipping = false;
	Deck.SkipMinutes = 0;
	LoadNextSlot(Context, State);
	return true;
}

void URecordBehavior::SetBackSide(FChannelState& State, FName MaterialId, bool bBackSide) const
{
	FRecordDeckState& Deck = State.Record;
	const int32 Slot = FindDiscSlot(Deck, MaterialId);

	if (Slot == INDEX_NONE)
	{
		return;
	}

	Deck.Slots[Slot].bBackSide = bBackSide;

	if (IsPlaySlot(Deck, Slot))
	{
		Deck.bBackSide = bBackSide;
	}
}

int32 URecordBehavior::FindJacketTarget(const FChannelContext& Context, const FChannelState& State, int32 AimedSlot) const
{
	const TArray<FRecordSlot>& Slots = State.Record.Slots;
	const int32 Count = GetSlotCount(Context);

	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (!Slots.IsValidIndex(Index) || Slots[Index].JacketId.IsNone())
		{
			return Index;
		}
	}

	return FMath::Clamp(AimedSlot, 0, Count - 1);
}

void URecordBehavior::PlaceJacket(FChannelState& State, int32 Slot, FName MaterialId) const
{
	TArray<FRecordSlot>& Slots = State.Record.Slots;

	if (Slot < 0 || FindJacketSlot(State.Record, MaterialId) != INDEX_NONE)
	{
		return;
	}

	Slots.SetNum(FMath::Max(Slots.Num(), Slot + 1));
	Slots[Slot].JacketId = MaterialId;
}

void URecordBehavior::TakeJacket(FChannelState& State, FName MaterialId) const
{
	const int32 Index = FindJacketSlot(State.Record, MaterialId);

	if (Index != INDEX_NONE)
	{
		FRecordSlot& Slot = State.Record.Slots[Index];
		Slot.JacketId = Slot.DiscId;
	}
}

void URecordBehavior::ReturnAllJackets(FChannelState& State) const
{
	for (FRecordSlot& Slot : State.Record.Slots)
	{
		Slot.JacketId = Slot.DiscId;
	}
}

bool URecordBehavior::CanTakeOutRecord(const FChannelContext& Context, const FChannelState& State, int32 HeldCount)
{
	const int32 Inserted = Algo::CountIf(State.Record.Slots, [](const FRecordSlot& Slot) { return !Slot.DiscId.IsNone(); });
	return Inserted + HeldCount < GetSlotCount(Context);
}

int32 URecordBehavior::GetSlotCount(const FChannelContext& Context)
{
	return FMath::Max(Context.Modifiers.RecordSlots, 1);
}

bool URecordBehavior::IsPlaySlot(const FRecordDeckState& Deck, int32 Slot)
{
	return !Deck.bEmpty && Deck.PlaySlot == Slot;
}

int32 URecordBehavior::FindJacketSlot(const FRecordDeckState& Deck, FName MaterialId)
{
	return MaterialId.IsNone() ? INDEX_NONE : Deck.Slots.IndexOfByPredicate([MaterialId](const FRecordSlot& Slot) { return Slot.JacketId == MaterialId; });
}

int32 URecordBehavior::FindDiscSlot(const FRecordDeckState& Deck, FName MaterialId)
{
	return MaterialId.IsNone() ? INDEX_NONE : Deck.Slots.IndexOfByPredicate([MaterialId](const FRecordSlot& Slot) { return Slot.DiscId == MaterialId; });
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

int32 URecordBehavior::GetStatusCount(const FChannelContext& Context, const FChannelState& State, FName Status) const
{
	const FRecordDeckState& Deck = State.Record;

	if (Status == RecordStatus::Finished)
	{
		return !Deck.bEmpty && IsMainOff(Context, State) ? 1 : 0;
	}

	if (Status == RecordStatus::Skipping)
	{
		return Deck.bSkipping ? 1 : 0;
	}

	if (Status == RecordStatus::LoadedRecords)
	{
		return Algo::CountIf(Deck.Slots, [](const FRecordSlot& Slot) { return !Slot.DiscId.IsNone(); });
	}

	if (Status == RecordStatus::OwnedRecords)
	{
		return Algo::CountIf(Context.Definition.Materials, [&State](const UChannelMaterialDefinition* Material) { return Cast<URecordDefinition>(Material) && State.MaterialStock.FindRef(Material->MaterialId) > 0; });
	}

	return 0;
}

float URecordBehavior::GetLeadInSeconds(const FRecordDeckState& Deck) const
{
	return LeadInSeconds + Deck.ExtraLeadSeconds;
}

float URecordBehavior::GetSideMinutes(const FChannelContext& Context, const URecordDefinition& Record, const FRecordDeckState& Deck) const
{
	const float MusicSeconds = Record.GetMusicLength(Deck.bBackSide);

	if (MusicSeconds > 0.f)
	{
		return FMath::Max((GetLeadInSeconds(Deck) + MusicSeconds + TailSeconds) * GameTime::MinutesPerHour / FMath::Max(Context.RealSecondsPerGameHour, 0.1f), 1.f);
	}

	const TArray<FChannelGaugeDefinition>& Gauges = Context.Definition.Gauges;
	const float DrainPerMinute = Gauges.IsValidIndex(Record.GaugeIndex) ? Gauges[Record.GaugeIndex].GetDrainPerMinute() : 1.f;
	return FMath::Max(Context.Modifiers.DrainTimeMultiplier / DrainPerMinute, 1.f);
}

float URecordBehavior::GetMusicSeconds(const URecordDefinition& Record, const FRecordDeckState& Deck, float Gauge) const
{
	const float LeadIn = GetLeadInSeconds(Deck);
	return (1.f - Gauge) * (LeadIn + Record.GetMusicLength(Deck.bBackSide) + TailSeconds) - LeadIn;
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

	const URecordDefinition* First = nullptr;

	for (const UChannelMaterialDefinition* Material : Definition.Materials)
	{
		const URecordDefinition* Record = Cast<URecordDefinition>(Material);

		//사지 않은 판이 목록 앞에 있어도 가진 판부터 올림
		if (Record && State.MaterialStock.FindRef(Record->MaterialId) > 0)
		{
			return Record;
		}

		First = First ? First : Record;
	}

	return First;
}
