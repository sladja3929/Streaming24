// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/StreamSaveGame.h"

#include "Clock/DayPhase.h"
#include "Progress/NewGameStart.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSaveGame, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSaveGame, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UStreamSaveGame* UStreamSaveGame::MakeNewGame(const FNewGameStart& Start, bool bTutorial, int32 Seed)
{
	UStreamSaveGame* SaveGame = NewObject<UStreamSaveGame>();
	SaveGame->Version = CurrentVersion;
	SaveGame->TotalMinutes = (FMath::Max(Start.Day, 1) - 1) * GameTime::MinutesPerDay + Start.Hour * GameTime::MinutesPerHour;
	SaveGame->WakeMinutes = SaveGame->TotalMinutes - FMath::RoundToInt32(Start.AwakeHours * GameTime::MinutesPerHour);
	SaveGame->Money = Start.Money;
	SaveGame->WeatherSeed = Seed;
	SaveGame->Purchases = Start.Purchases;
	SaveGame->ActionCounts = Start.ActionCounts;

	for (const FNewGameChannel& Channel : Start.Channels)
	{
		FChannelState& State = SaveGame->Channels.AddDefaulted_GetRef();
		State.ChannelId = Channel.ChannelId;
		State.BroadcastState = Channel.bBroadcasting ? EBroadcastState::Live : EBroadcastState::Offline;
		State.Gauges = Channel.Gauges;
		State.MaterialStock = Channel.MaterialStock;
		State.LoadedMaterialId = Channel.LoadedMaterialId;
		State.ActionCounts = Channel.ActionCounts;
		State.Viewers = Channel.Viewers;
		State.Subscribers = Channel.Subscribers;
		State.LaunchEndMinutes = SaveGame->TotalMinutes + FMath::RoundToInt32(Channel.LaunchHoursLeft * GameTime::MinutesPerHour);
	}

	SaveGame->Missions.bTutorial = bTutorial;

	if (bTutorial)
	{
		SaveGame->WeatherOverrides.Add(FWeatherPeriod{ EStreamWeather::Clear, 0, MAX_int32 });
	}

	return SaveGame;
}

int32 UStreamSaveGame::PickWakeSlot(TConstArrayView<const UStreamSaveGame*> Slots, int32 Seed, int32 TotalMinutes)
{
	const int32 Day = TotalMinutes / GameTime::MinutesPerDay;
	int32 Best = INDEX_NONE;
	int32 BestPriority = 0;

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const UStreamSaveGame* Slot = Slots[Index];
		int32 Priority = 1;

		//시드는 새 게임마다 달라 같은 게임인지 구분하는 값으로도 씀
		if (!Slot || Slot->WeatherSeed != Seed)
		{
			Priority = 3;
		}
		else if (Slot->TotalMinutes / GameTime::MinutesPerDay == Day)
		{
			Priority = 4;
		}
		else if (Slot->TotalMinutes > TotalMinutes)
		{
			Priority = 2;
		}

		const bool bOlder = Priority == 1 && BestPriority == 1 && Slot->TotalMinutes < Slots[Best]->TotalMinutes;

		if (Priority > BestPriority || bOlder)
		{
			Best = Index;
			BestPriority = Priority;
		}
	}

	return Best;
}
