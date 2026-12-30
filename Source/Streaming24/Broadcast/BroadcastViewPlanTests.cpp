// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastViewPlan.h"
#include "Misc/AutomationTest.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastViewPlanTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastViewPlanTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	const FName ChannelA(TEXT("A"));
	const FName ChannelB(TEXT("B"));
	const FName ChannelC(TEXT("C"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBroadcastViewPickTest, "Streaming24.BroadcastView.PickNext", TestFlags)

bool FBroadcastViewPickTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("화면이 없으면 찍지 않음"), BroadcastViewPlan::PickNext({}), static_cast<int32>(INDEX_NONE));

	TArray<FBroadcastFeedTiming> Feeds;
	Feeds.Add({ 0.05f, 0.1f, true, true });
	Feeds.Add({ 0.3f, 0.4f, true, true });
	TestEqual(TEXT("간격이 차지 않으면 찍지 않음"), BroadcastViewPlan::PickNext(Feeds), static_cast<int32>(INDEX_NONE));

	Feeds[0].ElapsedSeconds = 0.11f;
	Feeds[1].ElapsedSeconds = 0.6f;
	TestEqual(TEXT("간격에 비해 더 늦은 화면을 먼저"), BroadcastViewPlan::PickNext(Feeds), 1);

	Feeds[0].bHasPicture = false;
	TestEqual(TEXT("빈 화면을 가장 먼저"), BroadcastViewPlan::PickNext(Feeds), 0);

	Feeds[0].bOnAir = false;
	Feeds[1].bOnAir = false;
	TestEqual(TEXT("꺼진 카메라는 찍지 않음"), BroadcastViewPlan::PickNext(Feeds), static_cast<int32>(INDEX_NONE));

	//프레임 시간이 흔들려도 간격이 일정한 프레임 수로 유지되는지 확인
	const auto CountFrames = [this](float Interval, float FrameSeconds, int32 ExpectedFrames)
	{
		float Elapsed = 0.f;
		int32 Frames = 0;
		int32 CaptureCount = 0;

		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			const float DeltaTime = FrameSeconds * (Frame % 2 == 0 ? 0.95f : 1.05f);
			const FBroadcastFeedTiming Timing = { Elapsed += DeltaTime, BroadcastViewPlan::GetDueSeconds(Interval, DeltaTime), true, true };
			++Frames;

			if (BroadcastViewPlan::PickNext(MakeArrayView(&Timing, 1)) == 0)
			{
				TestEqual(TEXT("찍는 간격(프레임 수)"), Frames, ExpectedFrames);
				Elapsed = 0.f;
				Frames = 0;
				++CaptureCount;
			}
		}

		TestEqual(TEXT("찍은 횟수"), CaptureCount, 120 / ExpectedFrames);
	};

	CountFrames(1.f / 30.f, 1.f / 60.f, 2);
	CountFrames(1.f / 30.f / 0.7f, 1.f / 60.f, 3);
	CountFrames(1.f / 30.f / 0.5f, 1.f / 60.f, 4);
	CountFrames(1.f / 200.f, 1.f / 60.f, 1);
	CountFrames(1.f / 30.f, 1.f / 120.f, 4);

	//느린 PC에서도 모든 화면이 번갈아 찍히는지 확인
	Feeds.Init({ 0.f, 0.1f, true, true }, 5);
	Feeds[0].Interval = 0.05f;
	TArray<int32> Counts;
	Counts.Init(0, Feeds.Num());

	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		for (FBroadcastFeedTiming& Feed : Feeds)
		{
			Feed.ElapsedSeconds += 1.f / 20.f;
		}

		const int32 Picked = BroadcastViewPlan::PickNext(Feeds);

		if (Feeds.IsValidIndex(Picked))
		{
			Feeds[Picked].ElapsedSeconds = 0.f;
			++Counts[Picked];
		}
	}

	TestTrue(TEXT("밀려나는 화면이 없음"), FMath::Min(Counts) >= 10);
	TestTrue(TEXT("간격이 짧은 화면을 더 자주"), Counts[0] > Counts[1]);

	//프레임 시간이 간격보다 훨씬 길어도 조작 중인 화면만 찍히지 않는지 확인
	constexpr float SlowFrameSeconds = 0.1f;
	Feeds.Init({ 0.f, BroadcastViewPlan::GetDueSeconds(0.1f, SlowFrameSeconds), true, true }, 5);
	Feeds[0].Interval = BroadcastViewPlan::GetDueSeconds(1.f / 30.f, SlowFrameSeconds);
	Counts.Init(0, Feeds.Num());

	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		for (FBroadcastFeedTiming& Feed : Feeds)
		{
			Feed.ElapsedSeconds += SlowFrameSeconds;
		}

		const int32 Picked = BroadcastViewPlan::PickNext(Feeds);

		if (Feeds.IsValidIndex(Picked))
		{
			Feeds[Picked].ElapsedSeconds = 0.f;
			++Counts[Picked];
		}
	}

	TestTrue(TEXT("느린 프레임에서도 밀려나는 화면이 없음"), FMath::Min(Counts) >= 10);

	TestEqual(TEXT("60fps를 지키면 줄이지 않음"), BroadcastViewPlan::GetSlowdown(1.f / 60.f, 60.f), 1.f);
	TestEqual(TEXT("무제한에서 60fps를 넘으면 줄이지 않음"), BroadcastViewPlan::GetSlowdown(1.f / 100.f, 0.f), 1.f);
	TestEqual(TEXT("30fps 제한을 지키면 줄이지 않음"), BroadcastViewPlan::GetSlowdown(1.f / 30.f, 30.f), 1.f);
	TestEqual(TEXT("144fps 제한을 지키면 줄이지 않음"), BroadcastViewPlan::GetSlowdown(1.f / 144.f, 144.f), 1.f);
	TestEqual(TEXT("60fps를 지키면 높은 제한에 못 미쳐도 두 배까지만"), BroadcastViewPlan::GetSlowdown(1.f / 70.f, 144.f), 2.f);
	TestTrue(TEXT("50fps면 두 배 넘게 줄임"), BroadcastViewPlan::GetSlowdown(1.f / 50.f, 60.f) > 2.f);
	TestTrue(TEXT("더 느릴수록 더 줄임"), BroadcastViewPlan::GetSlowdown(1.f / 40.f, 144.f) > BroadcastViewPlan::GetSlowdown(1.f / 50.f, 144.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBroadcastViewChannelsTest, "Streaming24.BroadcastView.Channels", TestFlags)

bool FBroadcastViewChannelsTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Opened = { ChannelA, ChannelB, ChannelC };
	TArray<FName> Slots;
	BroadcastViewPlan::AssignChannels(Opened, 2, Slots);
	TestEqual(TEXT("앞에서부터 채움"), Slots, TArray<FName>({ ChannelA, ChannelB }));

	TestTrue(TEXT("다음 채널"), BroadcastViewPlan::StepChannel(Opened, 0, 1, Slots));
	TestEqual(TEXT("다른 화면이 보는 채널은 건너뜀"), Slots, TArray<FName>({ ChannelC, ChannelB }));

	TestTrue(TEXT("이전 채널"), BroadcastViewPlan::StepChannel(Opened, 1, -1, Slots));
	TestEqual(TEXT("이전 방향"), Slots, TArray<FName>({ ChannelC, ChannelA }));

	BroadcastViewPlan::AssignChannels(Opened, 1, Slots);
	TestEqual(TEXT("화면이 줄면 앞의 화면 유지"), Slots, TArray<FName>({ ChannelC }));

	const TArray<FName> Two = { ChannelA, ChannelB };
	Slots = { ChannelC, ChannelB };
	BroadcastViewPlan::AssignChannels(Two, 2, Slots);
	TestEqual(TEXT("사라진 채널은 빼고 다시 채움"), Slots, TArray<FName>({ ChannelB, ChannelA }));
	TestFalse(TEXT("남는 채널이 없으면 그대로"), BroadcastViewPlan::StepChannel(Two, 0, 1, Slots));

	BroadcastViewPlan::AssignChannels({}, 2, Slots);
	TestTrue(TEXT("채널이 없으면 빈 목록"), Slots.IsEmpty());
	TestFalse(TEXT("빈 목록은 바꾸지 않음"), BroadcastViewPlan::StepChannel({}, 0, 1, Slots));
	return true;
}

#endif
