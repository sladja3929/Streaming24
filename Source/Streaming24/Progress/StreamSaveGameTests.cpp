// Fill out your copyright notice in the Description page of Project Settings.

#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Progress/StreamSaveGame.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSaveGameTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSaveGameTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSaveGameTest, "Streaming24.Progress.SaveRoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FStreamSaveGameTest::RunTest(const FString& Parameters)
{
	UStreamSaveGame* Source = NewObject<UStreamSaveGame>();
	Source->Version = UStreamSaveGame::CurrentVersion;
	Source->TotalMinutes = 12345;
	Source->Money = 9876.5;

	FChannelState& Channel = Source->Channels.AddDefaulted_GetRef();
	Channel.ChannelId = TEXT("Test");
	Channel.BroadcastState = EBroadcastState::Live;
	Channel.Gauges = { 0.75f, 0.2f };
	Channel.Subscribers = 321.0;
	Channel.TotalRevenue = 55.5;
	Channel.MaterialStock.Add(TEXT("Wood"), 4);
	Source->Purchases.Add(TEXT("Item"), 2);
	Source->bGoalReached = true;
	Source->WeatherSeed = -987654321;

	//사용자의 저장 슬롯을 건드리지 않도록 메모리에서 왕복
	TArray<uint8> Bytes;
	TestTrue(TEXT("직렬화"), UGameplayStatics::SaveGameToMemory(Source, Bytes));
	const UStreamSaveGame* Loaded = Cast<UStreamSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));

	if (!TestNotNull(TEXT("역직렬화"), Loaded) || !TestEqual(TEXT("채널 수"), Loaded->Channels.Num(), 1))
	{
		return false;
	}

	const FChannelState& LoadedChannel = Loaded->Channels[0];
	TestEqual(TEXT("버전"), Loaded->Version, Source->Version);
	TestEqual(TEXT("시각"), Loaded->TotalMinutes, Source->TotalMinutes);
	TestEqual(TEXT("돈"), Loaded->Money, Source->Money);
	TestEqual(TEXT("채널 ID"), LoadedChannel.ChannelId, FName(TEXT("Test")));
	TestTrue(TEXT("방송 상태"), LoadedChannel.BroadcastState == EBroadcastState::Live);
	TestEqual(TEXT("게이지"), LoadedChannel.Gauges, TArray<float>({ 0.75f, 0.2f }));
	TestEqual(TEXT("구독자"), LoadedChannel.Subscribers, 321.0);
	TestEqual(TEXT("누적 수익"), LoadedChannel.TotalRevenue, 55.5);
	TestEqual(TEXT("재고"), LoadedChannel.MaterialStock.FindRef(TEXT("Wood")), 4);
	TestEqual(TEXT("구매 횟수"), Loaded->Purchases.FindRef(TEXT("Item")), 2);
	TestTrue(TEXT("목표 달성"), Loaded->bGoalReached);
	TestEqual(TEXT("기후 시드"), Loaded->WeatherSeed, Source->WeatherSeed);
	return true;
}

#endif
