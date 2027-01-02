// Fill out your copyright notice in the Description page of Project Settings.

#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Progress/NewGameStart.h"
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
	Channel.ChannelName = TEXT("내 채널");
	Channel.BroadcastTitle = TEXT("내 방송");
	Channel.Icon = { TEXT("Picture_Cat"), TEXT("Blue") };
	Channel.BroadcastState = EBroadcastState::Live;
	Channel.ActionCounts.Add(TEXT("Action"), 7);
	Channel.Gauges = { 0.75f, 0.2f };
	Channel.Subscribers = 321.0;
	Channel.PastDays = { { 7, 300.0, 1.5, 2880.0, 1440 }, { 8, 310.0, 2.5, 4320.0, 1440, 30 } };
	Channel.Today = { 0, 0.0, 0.5, 90.0, 60 };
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
	Source->Loan.NextPaymentMinutes = 14400;
	Source->Loan.PassedPayments = 2;
	Source->Loan.Overdue = 100.0;
	Source->WeatherSeed = -987654321;
	Source->WakeMinutes = 12000;
	Source->PendingRevenue = 12.5;
	Source->LastSettlement.Revenue = 7.25;
	Channel.LaunchEndMinutes = 13000;
	Channel.LaunchScale = 0.25;
	Channel.Freshness = 0.35;
	FChannelState& Closed = Source->ClosedChannels.AddDefaulted_GetRef();
	Closed.ChannelId = TEXT("Closed");
	Closed.bNeverOpened = true;
	Source->ActionCounts.Add(TEXT("Sleep"), 3);
	Source->WeatherOverrides.Add({ EStreamWeather::Rain, 100, 280 });
	Source->Missions.bTutorial = true;
	Source->Missions.CompletedGroups.Add(TEXT("First"));
	Source->Missions.ActiveGroup = TEXT("Second");
	Source->Missions.Lines = { { true, 0 }, { false, 4 } };
	Source->Missions.NextClipMinutes = 12400;
	Source->Missions.RainEndMinutes = 280;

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
	TestTrue(TEXT("지은 이름"), LoadedChannel.ChannelName == TEXT("내 채널") && LoadedChannel.BroadcastTitle == TEXT("내 방송"));
	TestTrue(TEXT("고른 아이콘"), LoadedChannel.Icon == Channel.Icon);
	TestTrue(TEXT("방송 상태"), LoadedChannel.BroadcastState == EBroadcastState::Live);
	TestEqual(TEXT("게이지"), LoadedChannel.Gauges, TArray<float>({ 0.75f, 0.2f }));
	TestEqual(TEXT("구독자"), LoadedChannel.Subscribers, 321.0);
	TestTrue(TEXT("자정마다 남긴 기록"), LoadedChannel.PastDays.Num() == 2 && LoadedChannel.PastDays[1].Day == 8 && LoadedChannel.PastDays[1].Subscribers == 310.0 && LoadedChannel.PastDays[1].Revenue == 2.5 && LoadedChannel.PastDays[1].GetAverageViewers() == 3.0 && LoadedChannel.PastDays[1].AccidentMinutes == 30);
	TestTrue(TEXT("오늘의 기록"), LoadedChannel.Today.Revenue == 0.5 && LoadedChannel.Today.GetAverageViewers() == 1.5);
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
	TestTrue(TEXT("대출"), Loaded->Loan.NextPaymentMinutes == 14400 && Loaded->Loan.PassedPayments == 2 && Loaded->Loan.Overdue == 100.0);
	TestEqual(TEXT("기후 시드"), Loaded->WeatherSeed, Source->WeatherSeed);
	TestEqual(TEXT("깨어난 시각"), Loaded->GetWakeMinutes(), 12000);
	TestTrue(TEXT("정산 예정액과 지난 정산"), Loaded->PendingRevenue == 12.5 && Loaded->LastSettlement.Revenue == 7.25);
	TestTrue(TEXT("초반 유입과 신선도"), LoadedChannel.LaunchEndMinutes == 13000 && LoadedChannel.LaunchScale == 0.25 && LoadedChannel.Freshness == 0.35);
	TestTrue(TEXT("열려 있지 않은 채널의 장비"), Loaded->ClosedChannels.Num() == 1 && Loaded->ClosedChannels[0].ChannelId == TEXT("Closed") && Loaded->ClosedChannels[0].bNeverOpened);
	TestEqual(TEXT("채널과 관계없는 행동"), Loaded->ActionCounts.FindRef(TEXT("Sleep")), 3);

	if (TestEqual(TEXT("정해 둔 날씨 수"), Loaded->WeatherOverrides.Num(), 1))
	{
		const FWeatherPeriod& Rain = Loaded->WeatherOverrides[0];
		TestTrue(TEXT("정해 둔 비"), Rain.Weather == EStreamWeather::Rain && Rain.StartMinutes == 100 && Rain.EndMinutes == 280);
	}

	const FMissionProgress& Missions = Loaded->Missions;
	TestTrue(TEXT("튜토리얼 진행"), Missions.bTutorial && Missions.CompletedGroups.Contains(TEXT("First")) && Missions.ActiveGroup == TEXT("Second"));
	TestTrue(TEXT("임무 줄"), Missions.Lines.Num() == 2 && Missions.Lines[0].bDone && !Missions.Lines[1].bDone && Missions.Lines[1].StartCount == 4);
	TestTrue(TEXT("튜토리얼 예약"), Missions.NextClipMinutes == 12400 && Missions.RainEndMinutes == 280);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamWakeSlotTest, "Streaming24.Progress.WakeSlot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FStreamWakeSlotTest::RunTest(const FString& Parameters)
{
	const auto Make = [](int32 Seed, int32 Day, int32 Hour)
	{
		UStreamSaveGame* Slot = NewObject<UStreamSaveGame>();
		Slot->WeatherSeed = Seed;
		Slot->TotalMinutes = (Day * 24 + Hour) * 60;
		return Slot;
	};

	const int32 Now = (5 * 24 + 9) * 60;
	const UStreamSaveGame* Day2 = Make(1, 2, 9);
	const UStreamSaveGame* Day3 = Make(1, 3, 9);
	const UStreamSaveGame* Day4 = Make(1, 4, 9);
	const UStreamSaveGame* Day6 = Make(1, 6, 9);
	const UStreamSaveGame* Today = Make(1, 5, 2);
	const UStreamSaveGame* Other = Make(2, 4, 9);
	TestEqual(TEXT("모두 차면 가장 오래된 날"), UStreamSaveGame::PickWakeSlot({ Day3, Day2, Day4 }, 1, Now), 1);
	TestEqual(TEXT("빈 자리 먼저"), UStreamSaveGame::PickWakeSlot({ Day3, Day2, nullptr }, 1, Now), 2);
	TestEqual(TEXT("다른 게임의 저장 먼저"), UStreamSaveGame::PickWakeSlot({ Day3, Other, Day2 }, 1, Now), 1);
	TestEqual(TEXT("같은 날은 하나만 남김"), UStreamSaveGame::PickWakeSlot({ nullptr, Day2, Today }, 1, Now), 2);
	TestEqual(TEXT("되돌아온 뒤에는 버려진 앞날 먼저"), UStreamSaveGame::PickWakeSlot({ Day2, Day3, Day6 }, 1, Now), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamNewGameTest, "Streaming24.Progress.NewGame", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FStreamNewGameTest::RunTest(const FString& Parameters)
{
	FNewGameStart Start;
	Start.Day = 2;
	Start.Hour = 7;
	Start.AwakeHours = 5.f;
	Start.Money = 450.0;
	Start.Purchases.Add(TEXT("Set"), 1);
	Start.ActionCounts.Add(TEXT("Sleep"), 1);
	FNewGameChannel& Channel = Start.Channels.AddDefaulted_GetRef();
	Channel.ChannelId = TEXT("Test");
	Channel.bBroadcasting = true;
	Channel.Gauges = { 0.f };
	Channel.MaterialStock.Add(TEXT("Wood"), 3);
	Channel.Subscribers = 200.0;
	Channel.LaunchHoursLeft = 49.f;

	const UStreamSaveGame* Skipped = UStreamSaveGame::MakeNewGame(Start, false, 77);
	const int32 Now = 31 * 60;
	TestEqual(TEXT("시작 시각"), Skipped->TotalMinutes, Now);
	TestEqual(TEXT("깨어난 시각"), Skipped->GetWakeMinutes(), Now - 5 * 60);
	TestTrue(TEXT("돈과 산 것"), Skipped->Money == 450.0 && Skipped->Purchases.FindRef(TEXT("Set")) == 1 && Skipped->ActionCounts.FindRef(TEXT("Sleep")) == 1);
	TestTrue(TEXT("건너뛰면 날씨를 고정하지 않음"), !Skipped->Missions.bTutorial && Skipped->WeatherOverrides.IsEmpty());

	if (TestEqual(TEXT("채널 수"), Skipped->Channels.Num(), 1))
	{
		const FChannelState& State = Skipped->Channels[0];
		TestTrue(TEXT("채널 상태"), State.ChannelId == TEXT("Test") && State.BroadcastState == EBroadcastState::Live && State.Gauges == TArray<float>({ 0.f }) && State.MaterialStock.FindRef(TEXT("Wood")) == 3);
		TestTrue(TEXT("구독자와 초반 유입"), State.Subscribers == 200.0 && State.LaunchEndMinutes == Now + 49 * 60);
	}

	const UStreamSaveGame* Tutorial = UStreamSaveGame::MakeNewGame(Start, true, 77);
	TestTrue(TEXT("튜토리얼은 맑음으로 고정"), Tutorial->Missions.bTutorial && Tutorial->WeatherOverrides.Num() == 1 && Tutorial->WeatherOverrides[0].Weather == EStreamWeather::Clear && Tutorial->WeatherOverrides[0].Contains(Now));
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
