// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/StreamProgressSubsystem.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Progress/StreamSaveGame.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamProgressSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamProgressSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	const TCHAR* const SaveSlotName = TEXT("StreamProgress");
	constexpr int32 SaveUserIndex = 0;
}

void UStreamProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UStreamTuningData* Tuning = UStreamTuningData::Get();
	Money = Tuning->NewGameMoney;
	//새 게임은 막 일어난 상태에서 시작
	WakeMinutes = Tuning->NewGameStartHour * GameTime::MinutesPerHour;
	WeatherSeed = FMath::Rand32();
}

bool UStreamProgressSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UStreamProgressSubsystem::AddMoney(double Amount)
{
	Money = FMath::Max(Money + Amount, 0.0);
	OnMoneyChanged.Broadcast(Money);
}

const FChannelState* UStreamProgressSubsystem::FindChannel(FName ChannelId) const
{
	return Channels.FindByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
}

FChannelState* UStreamProgressSubsystem::FindChannel(FName ChannelId)
{
	return Channels.FindByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
}

bool UStreamProgressSubsystem::OpenChannel(const UChannelDefinition& Definition)
{
	if (Definition.ChannelId.IsNone() || FindChannel(Definition.ChannelId))
	{
		return false;
	}

	FChannelState& Added = Channels.AddDefaulted_GetRef();
	Added.ChannelId = Definition.ChannelId;
	Definition.PrepareState(Added);

	DEBUG_LOG(TEXT("채널 개설: %s"), *Definition.ChannelId.ToString());
	OnChannelOpened.Broadcast(Definition.ChannelId);
	return true;
}

void UStreamProgressSubsystem::AddPurchase(FName ItemId)
{
	++Purchases.FindOrAdd(ItemId);
}

double UStreamProgressSubsystem::GetTotalRevenue() const
{
	double Total = 0.0;

	for (const FChannelState& Channel : Channels)
	{
		Total += Channel.TotalRevenue;
	}

	return Total;
}

void UStreamProgressSubsystem::UpdateGoal(double TargetRevenue)
{
	if (bGoalReached || TargetRevenue <= 0.0 || GetTotalRevenue() < TargetRevenue)
	{
		return;
	}

	bGoalReached = true;
	DEBUG_LOG(TEXT("목표 수익 달성: %.0f"), TargetRevenue);
	OnGoalReached.Broadcast();
}

bool UStreamProgressSubsystem::SaveProgress() const
{
	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	UStreamSaveGame* SaveGame = NewObject<UStreamSaveGame>();
	SaveGame->Version = UStreamSaveGame::CurrentVersion;
	SaveGame->TotalMinutes = Clock->GetTotalMinutes();
	SaveGame->Money = Money;
	SaveGame->Channels = Channels;
	SaveGame->Purchases = Purchases;
	SaveGame->bGoalReached = bGoalReached;
	SaveGame->WeatherSeed = WeatherSeed;
	SaveGame->WakeMinutes = WakeMinutes;

	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveGame, SaveSlotName, SaveUserIndex);
	DEBUG_LOG(TEXT("저장 %s: %d일차 %02d:%02d, 돈 %.0f, 채널 %d개"), bSaved ? TEXT("완료") : TEXT("실패"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Money, Channels.Num());
	return bSaved;
}

bool UStreamProgressSubsystem::HasSavedProgress() const
{
	return UGameplayStatics::DoesSaveGameExist(SaveSlotName, SaveUserIndex);
}

bool UStreamProgressSubsystem::LoadProgress()
{
	if (!HasSavedProgress())
	{
		DEBUG_LOG(TEXT("저장 데이터 없음"));
		return false;
	}

	const UStreamSaveGame* SaveGame = Cast<UStreamSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, SaveUserIndex));

	if (!SaveGame || SaveGame->Version != UStreamSaveGame::CurrentVersion)
	{
		DEBUG_LOG(TEXT("저장 데이터를 읽을 수 없음 (버전 %d, 현재 %d)"), SaveGame ? SaveGame->Version : -1, UStreamSaveGame::CurrentVersion);
		return false;
	}

	UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();

	if (!Clock->RestoreTime(SaveGame->TotalMinutes))
	{
		return false;
	}

	Money = SaveGame->Money;
	Channels = SaveGame->Channels;
	Purchases = SaveGame->Purchases;
	bGoalReached = SaveGame->bGoalReached;
	WeatherSeed = SaveGame->WeatherSeed;
	WakeMinutes = SaveGame->GetWakeMinutes();

	DEBUG_LOG(TEXT("로드 완료: %d일차 %02d:%02d, 돈 %.0f, 채널 %d개"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Money, Channels.Num());
	//돈 변경 알림을 받는 화면이 채널 상태까지 복원된 뒤 읽도록 나중에 발행
	OnProgressLoaded.Broadcast();
	OnMoneyChanged.Broadcast(Money);
	return true;
}
