// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/LiveChat.h"
#include "Data/LiveChatData.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogLiveChatTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogLiveChatTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	FChatLineSet MakeSet(const TCHAR* Prefix, int32 Count)
	{
		FChatLineSet Set;

		for (int32 Index = 0; Index < Count; ++Index)
		{
			Set.Lines.Add(FText::FromString(FString::Printf(TEXT("%s%d"), Prefix, Index)));
		}

		return Set;
	}

	FLiveChatTuning MakeTuning()
	{
		FLiveChatTuning Tuning;
		Tuning.ViewerNames = MakeSet(TEXT("Name"), 30).Lines;
		Tuning.CommonLines.Add(MakeSet(TEXT("Common"), 30));
		return Tuning;
	}

	//60fps로 나눠 흘려보낸 동안 올라온 수
	int32 CountMessages(const FLiveChatTuning& Tuning, double Viewers, float Seconds)
	{
		FRandomStream Random(1234);
		FChatFeed Feed;

		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += 1.f / 60.f)
		{
			LiveChat::Advance(Tuning, {}, FChatSituation(), Viewers, 1.f / 60.f, Random, Feed);
		}

		return Feed.NextSerial;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveChatRateTest, "Streaming24.LiveChat.Rate", TestFlags)

bool FLiveChatRateTest::RunTest(const FString& Parameters)
{
	const FLiveChatTuning Tuning = MakeTuning();
	TestEqual(TEXT("아무도 없으면 조용함"), LiveChat::GetMessagesPerMinute(Tuning, 0.0), 0.f);
	TestTrue(TEXT("시청자가 많을수록 빨라짐"), LiveChat::GetMessagesPerMinute(Tuning, 200.0) > LiveChat::GetMessagesPerMinute(Tuning, 50.0));
	TestEqual(TEXT("읽을 수 있는 속도까지만"), LiveChat::GetMessagesPerMinute(Tuning, 1000000.0), Tuning.MaxPerMinute);
	TestEqual(TEXT("아무도 없으면 올라오지 않음"), CountMessages(Tuning, 0.0, 600.f), 0);

	//30분 동안 평균 약 570개
	const float Expected = LiveChat::GetMessagesPerMinute(Tuning, 200.0) * 30.f;
	TestTrue(TEXT("실제로 올라온 수가 정한 속도와 맞음"), FMath::IsNearlyEqual(CountMessages(Tuning, 200.0, 1800.f), Expected, Expected * 0.15f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveChatLinesTest, "Streaming24.LiveChat.Lines", TestFlags)

bool FLiveChatLinesTest::RunTest(const FString& Parameters)
{
	FChatLineSet Rain = MakeSet(TEXT("Rain"), 3);
	Rain.Weathers = { EStreamWeather::Rain };
	FChatLineSet Night = MakeSet(TEXT("Night"), 3);
	Night.Phases = { EDayPhase::Night };
	FChatLineSet Accident = MakeSet(TEXT("Accident"), 3);
	Accident.bAccident = true;

	TestTrue(TEXT("비 오는 날의 문구"), LiveChat::Matches(Rain, { EDayPhase::Day, EStreamWeather::Rain, false }));
	TestFalse(TEXT("맑은 날에는 비 문구가 나오지 않음"), LiveChat::Matches(Rain, { EDayPhase::Day, EStreamWeather::Clear, false }));
	TestFalse(TEXT("낮에는 밤 문구가 나오지 않음"), LiveChat::Matches(Night, { EDayPhase::Day, EStreamWeather::Clear, false }));
	TestTrue(TEXT("사고 중에는 사고 문구"), LiveChat::Matches(Accident, { EDayPhase::Day, EStreamWeather::Clear, true }));
	TestFalse(TEXT("사고 중에는 평소 문구가 나오지 않음"), LiveChat::Matches(MakeSet(TEXT("Common"), 1), { EDayPhase::Day, EStreamWeather::Clear, true }));

	//사고 문구만 있는 채널에서 사고가 난 경우
	const FLiveChatTuning Tuning = MakeTuning();
	FRandomStream Random(7);
	FChatFeed Feed;
	LiveChat::Advance(Tuning, MakeArrayView(&Accident, 1), { EDayPhase::Day, EStreamWeather::Clear, true }, 500.0, 60.f, Random, Feed);
	TestTrue(TEXT("사고 중에도 채팅이 올라옴"), Feed.Messages.Num() > 0);

	for (const FChatMessage& Message : Feed.Messages)
	{
		TestTrue(TEXT("모두 사고 문구"), Message.Text.ToString().StartsWith(TEXT("Accident")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLiveChatFeedTest, "Streaming24.LiveChat.Feed", TestFlags)

bool FLiveChatFeedTest::RunTest(const FString& Parameters)
{
	const FLiveChatTuning Tuning = MakeTuning();
	FRandomStream Random(42);
	FChatFeed Feed;

	//오래 비운 채널을 다시 본 경우
	LiveChat::Advance(Tuning, {}, FChatSituation(), 1000.0, 36000.f, Random, Feed);
	TestTrue(TEXT("남길 수 있는 줄 수까지만"), Feed.Messages.Num() > 0 && Feed.Messages.Num() <= Tuning.MaxMessages);
	TestTrue(TEXT("밀린 시간만큼 한꺼번에 만들지 않음"), Feed.NextSerial < Tuning.MaxMessages * 3);
	TestEqual(TEXT("마지막 줄이 가장 새 번호"), Feed.Messages.Last().Serial, Feed.NextSerial - 1);

	for (int32 Index = 1; Index < Feed.Messages.Num(); ++Index)
	{
		TestEqual(TEXT("번호가 이어짐"), Feed.Messages[Index].Serial, Feed.Messages[Index - 1].Serial + 1);
		TestFalse(TEXT("같은 말이 잇달아 나오지 않음"), Feed.Messages[Index].Text.EqualTo(Feed.Messages[Index - 1].Text));
		TestFalse(TEXT("같은 사람이 잇달아 말하지 않음"), Feed.Messages[Index].Author.EqualTo(Feed.Messages[Index - 1].Author));
	}

	FChatFeed Empty;
	LiveChat::Advance(FLiveChatTuning(), {}, FChatSituation(), 1000.0, 60.f, Random, Empty);
	TestEqual(TEXT("문구가 없으면 비워 둠"), Empty.Messages.Num(), 0);
	return true;
}

#endif
