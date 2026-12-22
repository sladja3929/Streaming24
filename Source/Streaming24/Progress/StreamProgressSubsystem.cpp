// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/StreamProgressSubsystem.h"
#include "Clock/GameClockSubsystem.h"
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

	Money = UStreamTuningData::Get()->NewGameMoney;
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

FChannelState& UStreamProgressSubsystem::FindOrAddChannel(FName ChannelId)
{
	if (FChannelState* Found = Channels.FindByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; }))
	{
		return *Found;
	}

	FChannelState& Added = Channels.AddDefaulted_GetRef();
	Added.ChannelId = ChannelId;
	return Added;
}

bool UStreamProgressSubsystem::SaveProgress() const
{
	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	UStreamSaveGame* SaveGame = NewObject<UStreamSaveGame>();
	SaveGame->Version = UStreamSaveGame::CurrentVersion;
	SaveGame->TotalMinutes = Clock->GetTotalMinutes();
	SaveGame->Money = Money;
	SaveGame->Channels = Channels;

	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveGame, SaveSlotName, SaveUserIndex);
	DEBUG_LOG(TEXT("저장 %s: %d일차 %02d:%02d, 돈 %.0f, 채널 %d개"), bSaved ? TEXT("완료") : TEXT("실패"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Money, Channels.Num());
	return bSaved;
}

bool UStreamProgressSubsystem::LoadProgress()
{
	if (!UGameplayStatics::DoesSaveGameExist(SaveSlotName, SaveUserIndex))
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

	DEBUG_LOG(TEXT("로드 완료: %d일차 %02d:%02d, 돈 %.0f, 채널 %d개"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Money, Channels.Num());
	OnMoneyChanged.Broadcast(Money);
	OnProgressLoaded.Broadcast();
	return true;
}
