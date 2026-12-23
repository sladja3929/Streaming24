// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimSubsystem.h"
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
	Progress->OnChannelOpened.AddUObject(this, &UBroadcastSimSubsystem::HandleChannelOpened);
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

	if (Definition->bOpenAtNewGame)
	{
		Progress->OpenChannel(*Definition);
	}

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
	return FChannelContext{ Definition, Clock->GetPhaseWeights(), Weather->GetWeather(), Shop->GetModifiers(Definition.ChannelId) };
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

void UBroadcastSimSubsystem::HandleMinuteStep(int32 TotalMinutes)
{
	double Revenue = 0.0;

	for (const AChannelStation* Station : Stations)
	{
		const UChannelDefinition& Definition = *Station->GetDefinition();
		FChannelState* FoundState = Progress->FindChannel(Definition.ChannelId);

		if (!FoundState)
		{
			continue;
		}

		FChannelState& State = *FoundState;
		//PIE 중 게이지 구성을 바꿔도 상태와 어긋나지 않도록 매 스텝 확인
		Definition.PrepareState(State);
		const EBroadcastState Previous = State.BroadcastState;
		Revenue += BroadcastSimulation::AdvanceMinute(MakeContext(Definition), Clock->GetTuning(), State);

		if (State.BroadcastState != Previous)
		{
			DEBUG_LOG(TEXT("%s 방송 상태: %s (%d일차 %02d:%02d)"), *Definition.ChannelId.ToString(), *UEnum::GetValueAsString(State.BroadcastState), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute());
		}
	}

	if (Revenue > 0.0)
	{
		//돈 변경 알림을 받는 화면이 달성 여부까지 읽도록 먼저 확인
		Progress->UpdateGoal(Clock->GetTuning().TargetRevenue);
		Progress->AddMoney(Revenue);
	}
}

void UBroadcastSimSubsystem::HandleProgressLoaded()
{
	for (AChannelStation* Station : Stations)
	{
		const UChannelDefinition& Definition = *Station->GetDefinition();

		//저장 시점에 없던 기본 채널·게이지·재료를 채움
		if (FChannelState* State = Progress->FindChannel(Definition.ChannelId))
		{
			Definition.PrepareState(*State);
		}
		else if (Definition.bOpenAtNewGame)
		{
			Progress->OpenChannel(Definition);
		}

		Station->DiscardTakenMaterials();
		Station->RefreshOpened();
	}
}

void UBroadcastSimSubsystem::HandleChannelOpened(FName ChannelId)
{
	if (AChannelStation* Station = FindStation(ChannelId))
	{
		Station->RefreshOpened();
	}
}
