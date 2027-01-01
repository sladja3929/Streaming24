// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogClipEventsTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogClipEventsTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
	constexpr int32 TestSeed = 20261223;

	const FName CommonId(TEXT("Common"));
	const FName RareId(TEXT("Rare"));

	//에셋 수치 조정에 영향받지 않도록 테스트 전용 값 사용. 게이지가 없어 방송 사고가 나지 않음
	struct FClipFixture
	{
		UChannelDefinition* Definition = NewObject<UChannelDefinition>();
		FClipTuning Tuning;
		FDayPhaseWeights PhaseWeights;
		EStreamWeather Weather = EStreamWeather::Clear;
		EStreamSeason Season = EStreamSeason::Spring;
		EDayPhase Phase = EDayPhase::Day;
		int32 TotalMinutes = 0;
		FChannelState State;

		FClipFixture()
		{
			Definition->ChannelId = TEXT("Test");
			Definition->BaseInflow = 20.f;
			Definition->SubscriberViewRatio = 0.1f;
			Definition->ClipEventsPerDay = 1.5f;
			AddEvent(CommonId, EClipRarity::Common, 3.f);
			AddEvent(RareId, EClipRarity::Rare, 1.f);
			Tuning.MinGapHours = 4.f;
			Tuning.CommonInflowRatio = 0.5f;
			Tuning.RareInflowRatio = 1.5f;
			Tuning.InflowHalfLifeHours = 2.f;
			PhaseWeights[EDayPhase::Day] = 1.f;
			State.BroadcastState = EBroadcastState::Live;
		}

		void AddEvent(FName EventId, EClipRarity Rarity, float Weight)
		{
			FClipEventDefinition& Event = Definition->ClipEvents.AddDefaulted_GetRef();
			Event.EventId = EventId;
			Event.Rarity = Rarity;
			Event.Weight = Weight;
			Event.DurationMinutes = 20;
		}

		FChannelContext MakeContext() const { return FChannelContext{ *Definition, PhaseWeights, Weather, FChannelModifiers(), Season, Phase, TotalMinutes }; }

		//시작한 이벤트 수 반환
		int32 Advance(int32 Minutes, TArray<int32>* OutStarts = nullptr)
		{
			int32 Count = 0;

			for (int32 Index = 0; Index < Minutes; ++Index)
			{
				const int32 PreviousEnd = State.ActiveClipEvent.EndMinutes;
				++TotalMinutes;
				ClipEvents::AdvanceMinute(MakeContext(), Tuning, TestSeed, State);

				if (State.ActiveClipEvent.IsActive() && State.ActiveClipEvent.EndMinutes != PreviousEnd)
				{
					++Count;

					if (OutStarts)
					{
						OutStarts->Add(TotalMinutes);
					}
				}
			}

			return Count;
		}

		void Start(int32 EventIndex) { ClipEvents::Start(Definition->ClipEvents[EventIndex], Tuning, TotalMinutes, State); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClipEventsConditionTest, "Streaming24.Clip.Conditions", TestFlags)

bool FClipEventsConditionTest::RunTest(const FString& Parameters)
{
	FClipFixture Fixture;
	FClipEventDefinition Event;
	const auto Meets = [&]() { return ClipEvents::MeetsConditions(Event, Fixture.MakeContext(), Fixture.State); };
	TestTrue(TEXT("조건이 비어 있으면 항상 가능"), Meets());

	Event.Phases = { EDayPhase::Evening, EDayPhase::Night };
	TestFalse(TEXT("다른 구간"), Meets());
	Fixture.Phase = EDayPhase::Night;
	TestTrue(TEXT("여러 구간 중 하나"), Meets());

	Event.Weathers = { EStreamWeather::Rain };
	TestFalse(TEXT("다른 기후"), Meets());
	Fixture.Weather = EStreamWeather::Rain;
	TestTrue(TEXT("맞는 기후"), Meets());

	Event.Seasons = { EStreamSeason::Winter };
	TestFalse(TEXT("다른 계절"), Meets());
	Fixture.Season = EStreamSeason::Winter;
	TestTrue(TEXT("모든 조건 충족"), Meets());

	Event.Choices = { TEXT("Choice") };
	TestFalse(TEXT("기본 채널 규칙에는 적용 중인 선택지가 없음"), Meets());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClipEventsPickTest, "Streaming24.Clip.Pick", TestFlags)

bool FClipEventsPickTest::RunTest(const FString& Parameters)
{
	FClipFixture Fixture;
	const auto PickId = [&](float Roll)
	{
		const FClipEventDefinition* Event = ClipEvents::Pick(Fixture.MakeContext(), Fixture.State, Roll);
		return Event ? Event->EventId : FName();
	};

	//비중 3 : 1
	TestEqual(TEXT("처음"), PickId(0.f), CommonId);
	TestEqual(TEXT("경계 앞"), PickId(0.74f), CommonId);
	TestEqual(TEXT("경계"), PickId(0.75f), RareId);
	TestEqual(TEXT("끝"), PickId(0.9999f), RareId);

	Fixture.Definition->ClipEvents[0].Weathers = { EStreamWeather::Snow };
	TestEqual(TEXT("조건이 맞는 이벤트만 후보"), PickId(0.f), RareId);
	Fixture.Definition->ClipEvents[1].Weight = 0.f;
	TestEqual(TEXT("후보 없음"), PickId(0.5f), FName());

	TestEqual(TEXT("하루 1.5회, 간격 4시간"), ClipEvents::GetStartChance(1.5f, 4.f), 1.f / 720.f);
	TestEqual(TEXT("0회면 시작하지 않음"), ClipEvents::GetStartChance(0.f, 4.f), 0.f);
	TestEqual(TEXT("간격보다 잦으면 간격이 끝나자마자 시작"), ClipEvents::GetStartChance(24.f, 4.f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClipEventsScheduleTest, "Streaming24.Clip.Schedule", TestFlags)

bool FClipEventsScheduleTest::RunTest(const FString& Parameters)
{
	constexpr int32 Days = 400;
	FClipFixture Fixture;
	TArray<int32> Starts;
	const int32 Count = Fixture.Advance(Days * GameTime::MinutesPerDay, &Starts);
	TestEqual(TEXT("하루 평균 횟수"), static_cast<double>(Count) / Days, 1.5, 0.15);

	int32 MinGap = MAX_int32;

	for (int32 Index = 1; Index < Starts.Num(); ++Index)
	{
		MinGap = FMath::Min(MinGap, Starts[Index] - Starts[Index - 1]);
	}

	TestTrue(TEXT("시작 간격 4시간 이상"), MinGap >= 4 * GameTime::MinutesPerHour);

	//중간에 저장·로드해도 이어지는 일정이 같음
	FClipFixture First;
	First.Advance(3 * GameTime::MinutesPerDay + 77);
	FClipFixture Second;
	Second.TotalMinutes = First.TotalMinutes;
	Second.State = First.State;
	TArray<int32> FirstStarts;
	TArray<int32> SecondStarts;
	First.Advance(20 * GameTime::MinutesPerDay, &FirstStarts);
	Second.Advance(20 * GameTime::MinutesPerDay, &SecondStarts);
	TestTrue(TEXT("20일 동안 이벤트 발생"), !FirstStarts.IsEmpty());
	TestEqual(TEXT("로드 뒤 같은 일정"), FirstStarts, SecondStarts);

	//같은 시드라도 채널마다 다른 일정
	FClipFixture Other;
	Other.Definition->ChannelId = TEXT("Other");
	TArray<int32> OtherStarts;
	Other.Advance(Days * GameTime::MinutesPerDay, &OtherStarts);
	TestNotEqual(TEXT("다른 채널은 다른 일정"), OtherStarts, Starts);

	//시작 추첨과 종류 추첨이 서로 영향을 주면 자주 시작할수록 비중에서 벗어남
	FClipFixture Frequent;
	Frequent.Definition->ClipEventsPerDay = 5.925f;
	int32 FrequentCount = 0;
	int32 CommonCount = 0;

	for (int32 Index = 0; Index < Days * GameTime::MinutesPerDay; ++Index)
	{
		if (Frequent.Advance(1) > 0)
		{
			++FrequentCount;
			CommonCount += Frequent.State.ActiveClipEvent.EventId == CommonId ? 1 : 0;
		}
	}

	TestTrue(TEXT("비중을 볼 만큼 발생"), FrequentCount > 2000);
	TestEqual(TEXT("비중 3 : 1"), static_cast<double>(CommonCount) / FMath::Max(FrequentCount, 1), 0.75, 0.02);

	FClipFixture Offline;
	Offline.State.BroadcastState = EBroadcastState::Offline;
	TestEqual(TEXT("오프라인에서는 시작하지 않음"), Offline.Advance(30 * GameTime::MinutesPerDay), 0);
	Offline.State.BroadcastState = EBroadcastState::Accident;
	TestEqual(TEXT("방송 사고 중에는 시작하지 않음"), Offline.Advance(30 * GameTime::MinutesPerDay), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClipEventsLifetimeTest, "Streaming24.Clip.Lifetime", TestFlags)

bool FClipEventsLifetimeTest::RunTest(const FString& Parameters)
{
	FClipFixture Fixture;
	Fixture.TotalMinutes = 1000;
	Fixture.Start(0);
	Fixture.Advance(19);
	TestTrue(TEXT("지속 시간 동안 유지"), Fixture.State.ActiveClipEvent.IsActive());
	Fixture.Advance(1);
	TestFalse(TEXT("지속 시간 뒤 종료"), Fixture.State.ActiveClipEvent.IsActive());
	TestEqual(TEXT("다음 이벤트 가능 시각"), Fixture.State.NextClipEventMinutes, 1000 + 4 * GameTime::MinutesPerHour);

	Fixture.Start(0);
	Fixture.State.BroadcastState = EBroadcastState::Offline;
	Fixture.Advance(20);
	TestFalse(TEXT("오프라인이어도 정해진 시각에 종료"), Fixture.State.ActiveClipEvent.IsActive());

	Fixture.Start(0);
	Fixture.Definition->ClipEvents.RemoveAt(0);
	TestEqual(TEXT("정의에서 사라진 이벤트는 저장 불가"), static_cast<int32>(ClipEvents::Save(Fixture.MakeContext(), Fixture.Tuning, Fixture.State)), static_cast<int32>(EClipResult::Offline));
	Fixture.State.BroadcastState = EBroadcastState::Live;
	TestEqual(TEXT("방송을 켜도 이벤트 없음"), static_cast<int32>(ClipEvents::Save(Fixture.MakeContext(), Fixture.Tuning, Fixture.State)), static_cast<int32>(EClipResult::NoEvent));
	Fixture.Advance(1);
	TestFalse(TEXT("정의에서 사라진 이벤트 정리"), Fixture.State.ActiveClipEvent.IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClipEventsSaveTest, "Streaming24.Clip.Save", TestFlags)

bool FClipEventsSaveTest::RunTest(const FString& Parameters)
{
	FClipFixture Fixture;
	Fixture.State.Subscribers = 100.0;
	const auto Save = [&]() { return ClipEvents::Save(Fixture.MakeContext(), Fixture.Tuning, Fixture.State); };
	const auto Target = [&]() { return BroadcastSimulation::CalculateViewerTarget(Fixture.MakeContext(), Fixture.State).Viewers; };
	TestTrue(TEXT("이벤트 없음"), Save() == EClipResult::NoEvent);

	Fixture.Start(0);
	Fixture.State.BroadcastState = EBroadcastState::Offline;
	TestTrue(TEXT("오프라인"), Save() == EClipResult::Offline);
	TestEqual(TEXT("실패하면 보너스 없음"), Fixture.State.ClipInflow, 0.0);

	//유입 20 + 구독자 100 × 0.1 = 30. 신선도는 저장하면서 가득 차 유입을 줄이지 않음
	Fixture.State.BroadcastState = EBroadcastState::Live;
	Fixture.State.Freshness = 0.9;
	TestTrue(TEXT("저장"), Save() == EClipResult::Saved);
	TestEqual(TEXT("신선도가 오름"), Fixture.State.Freshness, 1.0, 0.0001);
	TestEqual(TEXT("일반 이벤트 보너스"), Fixture.State.ClipInflow, 15.0, 0.001);
	TestEqual(TEXT("목표 시청자에 더함"), Target(), 45.0, 0.001);
	TestTrue(TEXT("같은 이벤트는 한 번만"), Save() == EClipResult::AlreadySaved);
	TestEqual(TEXT("클립 수"), Fixture.State.ClipCounts.FindRef(CommonId), 1);
	TestEqual(TEXT("중복 저장은 보너스 없음"), Fixture.State.ClipInflow, 15.0, 0.001);

	Fixture.Start(1);
	TestTrue(TEXT("다음 이벤트 저장"), Save() == EClipResult::Saved);
	TestEqual(TEXT("앞선 보너스를 뺀 유입 기준으로 합산"), Fixture.State.ClipInflow, 60.0, 0.001);

	//반감기 2시간. 카메라를 꺼도 줄어듦
	Fixture.State.BroadcastState = EBroadcastState::Offline;
	Fixture.Advance(2 * GameTime::MinutesPerHour);
	TestEqual(TEXT("반감기 뒤 절반"), Fixture.State.ClipInflow, 30.0, 0.001);
	Fixture.Advance(2 * GameTime::MinutesPerDay);
	TestEqual(TEXT("충분히 지나면 0"), Fixture.State.ClipInflow, 0.0);
	TestEqual(TEXT("원래 목표로 복귀"), Target(), 30.0, 0.001);
	return true;
}

#endif
