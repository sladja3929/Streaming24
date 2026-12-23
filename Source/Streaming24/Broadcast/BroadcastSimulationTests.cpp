// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastSimulationTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastSimulationTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	//에셋 수치 조정에 영향받지 않도록 테스트 전용 값 사용
	struct FSimulationFixture
	{
		UChannelDefinition* Definition = NewObject<UChannelDefinition>();
		UStreamTuningData* Tuning = NewObject<UStreamTuningData>();
		FDayPhaseWeights PhaseWeights;
		EStreamWeather Weather = EStreamWeather::Clear;
		FChannelState State;

		explicit FSimulationFixture(int32 GaugeCount)
		{
			Definition->ChannelId = TEXT("Test");
			Definition->BaseInflow = 20.f;
			Definition->SubscriberViewRatio = 0.1f;
			Definition->SubscribersPerViewerHour = 0.05f;
			Definition->Gauges.SetNum(GaugeCount);

			for (FChannelGaugeDefinition& Gauge : Definition->Gauges)
			{
				Gauge.DrainHours = 2.f;
			}

			Tuning->RevenuePerViewerHour = 2.f;
			Tuning->ViewerRiseHalfLifeMinutes = 30.f;
			Tuning->ViewerFallHalfLifeMinutes = 60.f;
			Tuning->AccidentViewerHalfLifeMinutes = 20.f;
			Tuning->AccidentSubscriberHalfLifeHours = 1.f;
			PhaseWeights[EDayPhase::Day] = 1.f;
			Definition->PrepareState(State);
		}

		FChannelContext MakeContext() const { return FChannelContext{ *Definition, PhaseWeights, Weather }; }

		double Advance(int32 Minutes)
		{
			double Revenue = 0.0;

			for (int32 Index = 0; Index < Minutes; ++Index)
			{
				Revenue += BroadcastSimulation::AdvanceMinute(MakeContext(), *Tuning, State);
			}

			return Revenue;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBroadcastViewerTargetTest, "Streaming24.Broadcast.ViewerTarget", TestFlags)

bool FBroadcastViewerTargetTest::RunTest(const FString& Parameters)
{
	FSimulationFixture Fixture(2);
	Fixture.State.Subscribers = 100.0;
	TestEqual(TEXT("유입 + 구독자 × 시청 비율"), BroadcastSimulation::CalculateViewerTarget(Fixture.MakeContext(), Fixture.State).Viewers, 30.0, 0.001);

	Fixture.Definition->PhaseMultipliers.Day = 1.f;
	Fixture.Definition->PhaseMultipliers.Evening = 2.f;
	Fixture.PhaseWeights[EDayPhase::Day] = 0.5f;
	Fixture.PhaseWeights[EDayPhase::Evening] = 0.5f;
	TestEqual(TEXT("경계에서 섞인 시간대 배율"), BroadcastSimulation::CalculateViewerTarget(Fixture.MakeContext(), Fixture.State).Viewers, 45.0, 0.001);

	Fixture.Definition->WeatherMultipliers.Snow = 2.f;
	Fixture.Weather = EStreamWeather::Snow;
	TestEqual(TEXT("기후 배율"), BroadcastSimulation::CalculateViewerTarget(Fixture.MakeContext(), Fixture.State).Viewers, 90.0, 0.001);

	//기본 커브는 20%에서 품질 0.5, 낮은 게이지가 기준
	Fixture.State.Gauges = { 1.f, 0.2f };
	const FViewerTarget Target = BroadcastSimulation::CalculateViewerTarget(Fixture.MakeContext(), Fixture.State);
	TestEqual(TEXT("가장 낮은 게이지의 품질"), Target.Quality, 0.5f, 0.001f);
	TestEqual(TEXT("품질 반영"), Target.Viewers, 45.0, 0.001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBroadcastLiveTest, "Streaming24.Broadcast.Live", TestFlags)

bool FBroadcastLiveTest::RunTest(const FString& Parameters)
{
	//게이지가 없으면 품질이 고정되어 수렴만 확인할 수 있음
	FSimulationFixture Fixture(0);
	Fixture.Definition->SubscriberViewRatio = 0.f;
	BroadcastSimulation::SetBroadcasting(Fixture.MakeContext(), Fixture.State, true);
	TestTrue(TEXT("게이지 없는 채널은 방송 중"), Fixture.State.BroadcastState == EBroadcastState::Live);

	const double Revenue = Fixture.Advance(30);
	TestEqual(TEXT("증가 반감기 뒤 목표의 절반"), Fixture.State.Viewers, 10.0, 0.001);
	TestTrue(TEXT("구독자 증가"), Fixture.State.Subscribers > 0.0);
	TestEqual(TEXT("누적 수익은 분당 수익의 합"), Fixture.State.TotalRevenue, Revenue, 0.0001);
	TestEqual(TEXT("시간당 수익"), Fixture.State.RevenuePerHour, 20.0, 0.001);

	//구독자 증가와 수익은 둘 다 시청자 누적에 비례 (0.05 / 2)
	TestEqual(TEXT("구독자 전환율"), Fixture.State.Subscribers, Revenue * 0.025, 0.0001);

	Fixture.State.Viewers = 60.0;
	Fixture.Advance(60);
	TestEqual(TEXT("감소 반감기 뒤 차이의 절반"), Fixture.State.Viewers, 40.0, 0.001);

	Fixture.Advance(GameTime::MinutesPerDay);
	TestTrue(TEXT("게이지 없는 채널은 사고 없음"), Fixture.State.BroadcastState == EBroadcastState::Live);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBroadcastAccidentTest, "Streaming24.Broadcast.Accident", TestFlags)

bool FBroadcastAccidentTest::RunTest(const FString& Parameters)
{
	FSimulationFixture Fixture(1);
	BroadcastSimulation::SetBroadcasting(Fixture.MakeContext(), Fixture.State, true);
	Fixture.Advance(60);
	TestEqual(TEXT("절반 시점 게이지"), Fixture.State.Gauges[0], 0.5f, 0.001f);
	Fixture.Advance(59);
	TestTrue(TEXT("비기 직전까지 방송 중"), Fixture.State.BroadcastState == EBroadcastState::Live);
	//실수 누적 오차로 1분 늦게 빌 수 있음
	Fixture.Advance(2);
	TestTrue(TEXT("게이지가 비면 방송 사고"), Fixture.State.BroadcastState == EBroadcastState::Accident);

	Fixture.State.Viewers = 80.0;
	Fixture.State.Subscribers = 100.0;
	const double Revenue = Fixture.Advance(20);
	TestEqual(TEXT("사고 중 시청자 감소"), Fixture.State.Viewers, 40.0, 0.001);
	TestTrue(TEXT("사고 중 남은 시청자만큼 수익"), Revenue > 0.0);
	Fixture.Advance(40);
	TestEqual(TEXT("사고 중 구독자 감소"), Fixture.State.Subscribers, 50.0, 0.001);

	const UChannelBehavior& Behavior = Fixture.Definition->GetBehavior();
	TestFalse(TEXT("없는 게이지는 보충 거부"), Behavior.Refill(Fixture.MakeContext(), Fixture.State, 1, 0.5f));
	TestTrue(TEXT("보충"), Behavior.Refill(Fixture.MakeContext(), Fixture.State, 0, 5.f));
	TestEqual(TEXT("가득 찬 뒤 넘치지 않음"), Fixture.State.Gauges[0], 1.f);
	TestFalse(TEXT("가득 차면 보충 거부"), Behavior.Refill(Fixture.MakeContext(), Fixture.State, 0, 0.1f));
	BroadcastSimulation::RefreshBroadcastState(Fixture.MakeContext(), Fixture.State);
	TestTrue(TEXT("보충하면 방송 재개"), Fixture.State.BroadcastState == EBroadcastState::Live);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBroadcastOfflineTest, "Streaming24.Broadcast.Offline", TestFlags)

bool FBroadcastOfflineTest::RunTest(const FString& Parameters)
{
	FSimulationFixture Fixture(1);
	Fixture.State.Subscribers = 100.0;
	BroadcastSimulation::SetBroadcasting(Fixture.MakeContext(), Fixture.State, true);
	Fixture.Advance(30);
	const double Subscribers = Fixture.State.Subscribers;

	BroadcastSimulation::SetBroadcasting(Fixture.MakeContext(), Fixture.State, false);
	TestEqual(TEXT("끄면 시청자 0"), Fixture.State.Viewers, 0.0);
	TestEqual(TEXT("끄면 시간당 수익 0"), Fixture.State.RevenuePerHour, 0.0);
	TestEqual(TEXT("오프라인 수익 없음"), Fixture.Advance(180), 0.0);
	TestEqual(TEXT("오프라인 구독자 유지"), Fixture.State.Subscribers, Subscribers);
	TestEqual(TEXT("꺼져 있어도 게이지 감소"), Fixture.State.Gauges[0], 0.f);
	TestTrue(TEXT("게이지가 비어도 오프라인 유지"), Fixture.State.BroadcastState == EBroadcastState::Offline);

	BroadcastSimulation::SetBroadcasting(Fixture.MakeContext(), Fixture.State, true);
	TestTrue(TEXT("빈 채로 켜면 바로 방송 사고"), Fixture.State.BroadcastState == EBroadcastState::Accident);

	//저장 뒤 게이지가 추가된 경우 기존 값은 유지하고 새 게이지만 채움
	Fixture.State.Gauges = { 0.3f };
	Fixture.Definition->Gauges.AddDefaulted_GetRef().InitialRatio = 0.8f;
	Fixture.Definition->PrepareState(Fixture.State);
	TestEqual(TEXT("게이지 구성 변경 반영"), Fixture.State.Gauges, TArray<float>({ 0.3f, 0.8f }));
	return true;
}

#endif
