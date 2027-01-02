// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/LiveChatSubsystem.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogLiveChatSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogLiveChatSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	TAutoConsoleVariable<int32> CVarViewersOverride(
		TEXT("Stream.Chat.ViewersOverride"),
		-1,
		TEXT("채팅 속도를 계산할 시청자 수를 강제. 실제 시청자는 바꾸지 않음. 음수면 해제"),
		ECVF_Cheat);
}

void ULiveChatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Simulation = Collection.InitializeDependency<UBroadcastSimSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();
	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	Weather = Collection.InitializeDependency<UWeatherSubsystem>();
	Random.GenerateNewSeed();

	if (Simulation)
	{
		//PC를 보지 않는 동안 껐다 켠 방송에 이전 채팅이 남지 않게 함
		Simulation->OnBroadcastStarted.AddUObject(this, &ULiveChatSubsystem::ResetChat);
	}

	if (Progress)
	{
		Progress->OnChannelClosed.AddUObject(this, &ULiveChatSubsystem::HandleChannelClosed);
		Progress->OnProgressLoaded.AddUObject(this, &ULiveChatSubsystem::HandleProgressLoaded);
	}
}

bool ULiveChatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

const FChatFeed& ULiveChatSubsystem::Update(FName ChannelId)
{
	const FChannelState* State = Progress->FindChannel(ChannelId);
	const AChannelStation* Station = Simulation->FindStation(ChannelId);

	if (!State || !Station || State->BroadcastState == EBroadcastState::Offline)
	{
		ResetChat(ChannelId);
		return Chats.FindChecked(ChannelId).Feed;
	}

	FChannelChat& Chat = Chats.FindOrAdd(ChannelId);

	const FLiveChatTuning& Tuning = UStreamTuningData::Get()->LiveChat;
	const double Now = GetWorld()->GetTimeSeconds();
	const double Elapsed = Chat.UpdatedSeconds < 0.0 ? Tuning.BackfillSeconds : Now - Chat.UpdatedSeconds;
	Chat.UpdatedSeconds = Now;

	FChatSituation Situation;
	Situation.Phase = Clock->GetPhase();
	Situation.Weather = Weather->GetWeather();
	Situation.bAccident = State->BroadcastState == EBroadcastState::Accident;
	const int32 Forced = CVarViewersOverride.GetValueOnGameThread();
	LiveChat::Advance(Tuning, Station->GetDefinition()->ChatLines, Situation, Forced >= 0 ? Forced : State->Viewers, static_cast<float>(Elapsed), Random, Chat.Feed);
	return Chat.Feed;
}

void ULiveChatSubsystem::ResetChat(FName ChannelId)
{
	FChannelChat& Chat = Chats.FindOrAdd(ChannelId);
	Chat = FChannelChat();
	//켠 순간부터 채팅이 쌓임
	Chat.UpdatedSeconds = GetWorld()->GetTimeSeconds();
}

void ULiveChatSubsystem::HandleChannelClosed(FName ChannelId)
{
	Chats.Remove(ChannelId);
}

void ULiveChatSubsystem::HandleProgressLoaded()
{
	Chats.Reset();
}
