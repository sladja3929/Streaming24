// Fill out your copyright notice in the Description page of Project Settings.

#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Progress/StreamSaveGame.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSaveGameTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSaveGameTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	//클립과 행동 횟수 필드가 생기기 전의 저장 데이터를 흉내 냄
	struct FPreClipArchive : public FObjectAndNameAsStringProxyArchive
	{
		explicit FPreClipArchive(FArchive& Inner)
			: FObjectAndNameAsStringProxyArchive(Inner, false)
		{
		}

		virtual bool ShouldSkipProperty(const FProperty* Property) const override
		{
			const FName Name = Property->GetFName();
			return Name == GET_MEMBER_NAME_CHECKED(FChannelState, ActiveClipEvent) || Name == GET_MEMBER_NAME_CHECKED(FChannelState, NextClipEventMinutes)
				|| Name == GET_MEMBER_NAME_CHECKED(FChannelState, ClipCounts) || Name == GET_MEMBER_NAME_CHECKED(FChannelState, ClipInflow)
				|| Name == GET_MEMBER_NAME_CHECKED(FChannelState, ActionCounts);
		}
	};
}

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
	Channel.ActionCounts.Add(TEXT("Action"), 7);
	Channel.Gauges = { 0.75f, 0.2f };
	Channel.Subscribers = 321.0;
	Channel.TotalRevenue = 55.5;
	Channel.MaterialStock.Add(TEXT("Wood"), 4);
	Channel.LoadedMaterialId = TEXT("Wood");
	Channel.ActiveClipEvent = { TEXT("Event"), 12360, true };
	Channel.NextClipEventMinutes = 12600;
	Channel.ClipCounts.Add(TEXT("Event"), 3);
	Channel.ClipInflow = 12.25;
	Channel.HiddenDecor.Add(TEXT("Candle"));
	Channel.Record.bEmpty = true;
	Channel.Record.EmptyMinutes = 7;
	Channel.Record.bBackSide = true;
	Channel.Record.bAutoFlipped = true;
	Channel.Record.ExtraLeadSeconds = 4.5f;
	Channel.Record.PlaySlot = 1;
	Channel.Record.Slots = { { TEXT("Jazz"), TEXT("Ambient"), true, true }, { TEXT("CityPop"), TEXT("CityPop"), false, false } };
	Channel.Record.bSkipping = true;
	Channel.Record.SkipMinutes = 9;
	Channel.Record.NextSkipMinutes = 12700;
	Channel.Record.Dust.Add(TEXT("Jazz"), { 0.25f, 0.5f });
	Channel.Campfire.bOut = true;
	Channel.Campfire.Dampness = 0.4f;
	Source->Purchases.Add(TEXT("Item"), 2);
	Source->bGoalReached = true;
	Source->WeatherSeed = -987654321;
	Source->WakeMinutes = 12000;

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
	TestEqual(TEXT("해 본 행동 횟수"), LoadedChannel.ActionCounts.FindRef(TEXT("Action")), 7);
	TestEqual(TEXT("쓰고 있는 재료"), LoadedChannel.LoadedMaterialId, FName(TEXT("Wood")));
	TestEqual(TEXT("진행 중 이벤트"), LoadedChannel.ActiveClipEvent.EventId, FName(TEXT("Event")));
	TestEqual(TEXT("이벤트 종료 시각"), LoadedChannel.ActiveClipEvent.EndMinutes, 12360);
	TestTrue(TEXT("클립 저장 여부"), LoadedChannel.ActiveClipEvent.bSaved);
	TestEqual(TEXT("다음 이벤트 가능 시각"), LoadedChannel.NextClipEventMinutes, 12600);
	TestEqual(TEXT("클립 수"), LoadedChannel.ClipCounts.FindRef(TEXT("Event")), 3);
	TestEqual(TEXT("유입 보너스"), LoadedChannel.ClipInflow, 12.25);
	TestTrue(TEXT("치워 둔 꾸미기"), LoadedChannel.HiddenDecor.Num() == 1 && LoadedChannel.HiddenDecor.Contains(TEXT("Candle")));
	const FRecordDeckState& LoadedDeck = LoadedChannel.Record;
	TestTrue(TEXT("판을 집은 상태"), LoadedDeck.bEmpty && LoadedDeck.EmptyMinutes == 7);
	TestTrue(TEXT("올린 면"), LoadedDeck.bBackSide && LoadedDeck.bAutoFlipped);
	TestEqual(TEXT("늦게 시작하는 시간"), LoadedDeck.ExtraLeadSeconds, 4.5f);

	if (TestEqual(TEXT("자리 수"), LoadedDeck.Slots.Num(), 2))
	{
		const FRecordSlot& First = LoadedDeck.Slots[0];
		TestTrue(TEXT("첫 자리의 재킷과 판"), First.JacketId == TEXT("Jazz") && First.DiscId == TEXT("Ambient") && First.bBackSide && First.bPlayed);
		TestTrue(TEXT("트는 자리"), LoadedDeck.PlaySlot == 1 && LoadedDeck.Slots[1].DiscId == TEXT("CityPop") && !LoadedDeck.Slots[1].bPlayed);
	}

	TestTrue(TEXT("튀는 상태"), LoadedDeck.bSkipping && LoadedDeck.SkipMinutes == 9 && LoadedDeck.NextSkipMinutes == 12700);
	TestTrue(TEXT("면별 먼지"), LoadedDeck.Dust.FindRef(TEXT("Jazz")).Front == 0.25f && LoadedDeck.Dust.FindRef(TEXT("Jazz")).Back == 0.5f);
	TestTrue(TEXT("모닥불 상태"), LoadedChannel.Campfire.bOut && LoadedChannel.Campfire.Dampness == 0.4f);
	TestEqual(TEXT("구매 횟수"), Loaded->Purchases.FindRef(TEXT("Item")), 2);
	TestTrue(TEXT("목표 달성"), Loaded->bGoalReached);
	TestEqual(TEXT("기후 시드"), Loaded->WeatherSeed, Source->WeatherSeed);
	TestEqual(TEXT("깨어난 시각"), Loaded->GetWakeMinutes(), 12000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSaveGameWakeTest, "Streaming24.Progress.LoadBeforeSleep", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FStreamSaveGameWakeTest::RunTest(const FString& Parameters)
{
	//기본값과 같은 프로퍼티는 저장 파일에 쓰이지 않으므로 깨어난 시각이 없는 이전 저장과 같은 데이터가 됨
	UStreamSaveGame* Source = NewObject<UStreamSaveGame>();
	Source->Version = UStreamSaveGame::CurrentVersion;
	Source->TotalMinutes = 5000;

	TArray<uint8> Bytes;
	TestTrue(TEXT("직렬화"), UGameplayStatics::SaveGameToMemory(Source, Bytes));
	UStreamSaveGame* Loaded = Cast<UStreamSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));

	if (!TestNotNull(TEXT("역직렬화"), Loaded))
	{
		return false;
	}

	TestEqual(TEXT("저장한 시각에 깨어난 것으로 봄"), Loaded->GetWakeMinutes(), 5000);

	Loaded->WakeMinutes = 6000;
	TestEqual(TEXT("저장한 시각보다 늦을 수 없음"), Loaded->GetWakeMinutes(), 5000);

	Loaded->WakeMinutes = 0;
	TestEqual(TEXT("0시에 깨어난 기록은 그대로 사용"), Loaded->GetWakeMinutes(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSaveGamePreClipTest, "Streaming24.Progress.LoadBeforeClips", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FStreamSaveGamePreClipTest::RunTest(const FString& Parameters)
{
	FChannelState Source;
	Source.ChannelId = TEXT("Test");
	Source.Subscribers = 321.0;
	//기록되지 않아야 하는 값
	Source.ActiveClipEvent.EventId = TEXT("Event");
	Source.NextClipEventMinutes = 100;
	Source.ClipCounts.Add(TEXT("Event"), 3);
	Source.ClipInflow = 5.0;
	Source.ActionCounts.Add(TEXT("Action"), 3);

	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	FPreClipArchive SaveArchive(Writer);
	FChannelState::StaticStruct()->SerializeItem(SaveArchive, &Source, nullptr);

	FChannelState Loaded;
	FMemoryReader Reader(Bytes);
	FObjectAndNameAsStringProxyArchive LoadArchive(Reader, false);
	FChannelState::StaticStruct()->SerializeItem(LoadArchive, &Loaded, nullptr);

	TestEqual(TEXT("채널 ID"), Loaded.ChannelId, FName(TEXT("Test")));
	TestEqual(TEXT("구독자"), Loaded.Subscribers, 321.0);
	TestFalse(TEXT("진행 중 이벤트 없음"), Loaded.ActiveClipEvent.IsActive());
	TestEqual(TEXT("다음 이벤트 가능 시각"), Loaded.NextClipEventMinutes, 0);
	TestTrue(TEXT("클립 없음"), Loaded.ClipCounts.IsEmpty());
	TestEqual(TEXT("유입 보너스 없음"), Loaded.ClipInflow, 0.0);
	TestTrue(TEXT("해 본 행동 없음"), Loaded.ActionCounts.IsEmpty());
	return true;
}

#endif
