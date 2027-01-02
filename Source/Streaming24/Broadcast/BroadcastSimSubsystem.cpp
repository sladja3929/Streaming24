// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopSubsystem.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastSimSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastSimSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UBroadcastSimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();
	Weather = Collection.InitializeDependency<UWeatherSubsystem>();
	Shop = Collection.InitializeDependency<UShopSubsystem>();

	Clock->OnMinuteStep.AddUObject(this, &UBroadcastSimSubsystem::HandleMinuteStep);
	Progress->OnProgressLoaded.AddUObject(this, &UBroadcastSimSubsystem::HandleProgressLoaded);
	Progress->OnEquipmentAdded.AddUObject(this, &UBroadcastSimSubsystem::HandleEquipmentAdded);
	Progress->OnChannelClosed.AddUObject(this, &UBroadcastSimSubsystem::HandleChannelClosed);
}

bool UBroadcastSimSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UBroadcastSimSubsystem::RegisterStation(AChannelStation* Station)
{
	const UChannelDefinition* Definition = Station ? Station->GetDefinition() : nullptr;

	if (!Definition || Definition->ChannelId.IsNone())
	{
		DEBUG_LOG(TEXT("채널 정의나 ChannelId가 없어 등록하지 않음: %s"), *GetNameSafe(Station));
		return false;
	}

	if (FindStation(Definition->ChannelId))
	{
		DEBUG_LOG(TEXT("같은 채널이 이미 있어 등록하지 않음: %s (%s)"), *GetNameSafe(Station), *Definition->ChannelId.ToString());
		return false;
	}

	Stations.Add(Station);
	EnsureEquipment(*Definition);
	return true;
}

void UBroadcastSimSubsystem::UnregisterStation(AChannelStation* Station)
{
	Stations.Remove(Station);
}

AChannelStation* UBroadcastSimSubsystem::FindStation(FName ChannelId) const
{
	const TObjectPtr<AChannelStation>* Found = Stations.FindByPredicate([ChannelId](const AChannelStation* Station) { return Station->GetDefinition()->ChannelId == ChannelId; });
	return Found ? *Found : nullptr;
}

FChannelContext UBroadcastSimSubsystem::MakeContext(const UChannelDefinition& Definition) const
{
	return FChannelContext{ Definition, Clock->GetPhaseWeights(), Weather->GetWeather(), Shop->GetModifiers(Definition.ChannelId), Weather->GetSeason(), Clock->GetPhase(), Clock->GetTotalMinutes(),
		Progress->GetWeatherSeed(), SleepStartMinutes, Clock->GetTuning().RealSecondsPerGameHour, Weather->GetRainStrength(), Progress->GetMissions().bTutorial,
		Clock->GetTuning().StaleInflowRatio };
}

TOptional<FViewerTarget> UBroadcastSimSubsystem::GetViewerTarget(FName ChannelId) const
{
	const AChannelStation* Station = FindStation(ChannelId);
	const FChannelState* State = Progress->FindChannel(ChannelId);

	if (!Station || !State)
	{
		return {};
	}

	return BroadcastSimulation::CalculateViewerTarget(MakeContext(*Station->GetDefinition()), *State);
}

EClipResult UBroadcastSimSubsystem::SaveClip(FName ChannelId)
{
	const AChannelStation* Station = FindStation(ChannelId);
	FChannelState* State = Station ? Progress->FindChannel(ChannelId) : nullptr;

	if (!State)
	{
		return EClipResult::NoEvent;
	}

	const EClipResult Result = ClipEvents::Save(MakeContext(*Station->GetDefinition()), Clock->GetTuning().Clip, *State);

	if (Result == EClipResult::Saved)
	{
		DEBUG_LOG(TEXT("%s 클립 저장: %s, 유입 보너스 %.1f"), *ChannelId.ToString(), *State->ActiveClipEvent.EventId.ToString(), State->ClipInflow);
	}

	return Result;
}

bool UBroadcastSimSubsystem::ForceClipEvent(FName ChannelId, FName EventId)
{
	AChannelStation* Station = FindStation(ChannelId);
	FChannelState* State = Station ? Progress->FindChannel(ChannelId) : nullptr;

	if (!State)
	{
		return false;
	}

	const UChannelDefinition& Definition = *Station->GetDefinition();
	const FClipEventDefinition* Event = EventId.IsNone() && !Definition.ClipEvents.IsEmpty() ? &Definition.ClipEvents[0] : ClipEvents::FindEvent(Definition, EventId);

	if (!Event || Event->EventId.IsNone())
	{
		return false;
	}

	ClipEvents::Start(*Event, Clock->GetTuning().Clip, Clock->GetTotalMinutes(), *State);
	Station->RestartClipEvent();
	return true;
}

void UBroadcastSimSubsystem::HandleMinuteStep(int32 TotalMinutes)
{
	double Revenue = 0.0;

	for (const AChannelStation* Station : Stations)
	{
		const UChannelDefinition& Definition = *Station->GetDefinition();
		FChannelState* FoundState = Progress->FindOpenOrClosedChannel(Definition.ChannelId);

		if (!FoundState)
		{
			continue;
		}

		FChannelState& State = *FoundState;
		//PIE 중 게이지 구성을 바꿔도 상태와 어긋나지 않도록 매 스텝 확인
		Definition.PrepareState(State);
		const EBroadcastState Previous = State.BroadcastState;
		const FChannelContext Context = MakeContext(Definition);

		//열려 있지 않은 채널은 방송 계산 없이 장비만 돌아감
		if (!Station->IsOpened())
		{
			Definition.GetBehavior().AdvanceMinute(Context, State);
			continue;
		}

		Revenue += BroadcastSimulation::AdvanceMinute(Context, Clock->GetTuning(), State);
		ClipEvents::AdvanceMinute(Context, Clock->GetTuning().Clip, Progress->GetWeatherSeed(), State);

		if (State.BroadcastState != Previous)
		{
			DEBUG_LOG(TEXT("%s 방송 상태: %s (%d일차 %02d:%02d)"), *Definition.ChannelId.ToString(), *UEnum::GetValueAsString(State.BroadcastState), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute());
		}
	}

	Progress->AddPendingRevenue(Revenue);

	//방금 계산한 1분은 끝난 날에 속하므로 더한 뒤 정산
	if (TotalMinutes % GameTime::MinutesPerDay == 0)
	{
		Progress->RecordDay(TotalMinutes / GameTime::MinutesPerDay);
		Progress->Settle(TotalMinutes);
	}

	RefreshClipEvents();
	OnMinuteSimulated.Broadcast(TotalMinutes);
}

void UBroadcastSimSubsystem::RefreshClipEvents()
{
	//연출 액터의 BeginPlay가 채널을 개설하거나 스테이션을 바꿔도 안전하도록 복사본을 순회
	const TArray<TObjectPtr<AChannelStation>> CurrentStations = Stations;

	for (AChannelStation* Station : CurrentStations)
	{
		if (IsValid(Station))
		{
			Station->RefreshClipEvent();
		}
	}
}

void UBroadcastSimSubsystem::HandleProgressLoaded()
{
	for (AChannelStation* Station : Stations)
	{
		const UChannelDefinition& Definition = *Station->GetDefinition();

		//저장 시점에 없던 기본 채널·장비·게이지·재료를 채움
		EnsureEquipment(Definition);

		if (FChannelState* State = Progress->FindOpenOrClosedChannel(Definition.ChannelId))
		{
			Definition.PrepareState(*State);
		}

		ResetStation(*Station);
	}

	RefreshClipEvents();
}

void UBroadcastSimSubsystem::ResetStation(AChannelStation& Station)
{
	Station.DiscardTakenMaterials();
	Station.RefreshShown();
	Station.NotifyProgressLoaded();
}

void UBroadcastSimSubsystem::EnsureEquipment(const UChannelDefinition& Definition)
{
	if (Progress->FindOpenOrClosedChannel(Definition.ChannelId))
	{
		return;
	}

	if (Definition.bOpenAtNewGame)
	{
		Progress->OpenChannel(Definition);
	}
	else if (Shop->HasChannelSet(Definition))
	{
		Progress->AddEquipment(Definition);
	}
}

void UBroadcastSimSubsystem::HandleEquipmentAdded(FName ChannelId)
{
	if (AChannelStation* Station = FindStation(ChannelId))
	{
		ResetStation(*Station);
	}
}

void UBroadcastSimSubsystem::HandleChannelClosed(FName ChannelId)
{
	if (AChannelStation* Station = FindStation(ChannelId))
	{
		Station->RefreshClipEvent();
	}
}
