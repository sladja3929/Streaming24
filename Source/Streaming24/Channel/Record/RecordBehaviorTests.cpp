//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordBehaviorTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordBehaviorTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	//에셋 수치 조정에 영향받지 않도록 테스트 전용 값 사용
	struct FRecordFixture
	{
		UChannelDefinition* Definition = NewObject<UChannelDefinition>();
		URecordBehavior* Behavior = NewObject<URecordBehavior>();
		URecordDefinition* Ambient = NewObject<URecordDefinition>();
		URecordDefinition* Jazz = NewObject<URecordDefinition>();
		FDayPhaseWeights PhaseWeights;
		EStreamWeather Weather = EStreamWeather::Clear;
		FChannelState State;

		FRecordFixture()
		{
			Ambient->MaterialId = TEXT("Ambient");
			Ambient->RefillAmount = 1.f;
			Ambient->PhaseMultipliers.Morning = 1.5f;
			Jazz->MaterialId = TEXT("Jazz");
			Jazz->RefillAmount = 1.f;
			Jazz->PhaseMultipliers.Night = 1.4f;
			Jazz->WeatherMultipliers.Rain = 1.25f;
			Definition->Gauges.SetNum(1);
			Definition->Behavior = Behavior;
			Definition->Materials = { Ambient, Jazz };
			Definition->PrepareState(State);
		}

		FChannelContext MakeContext() const { return FChannelContext{ *Definition, PhaseWeights, Weather }; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordSwapTest, "Streaming24.Record.Swap", TestFlags)

bool FRecordSwapTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	FChannelState& State = Fixture.State;

	TestEqual(TEXT("처음 올려 둔 장르도 기록"), State.LoadedMaterialId, FName(TEXT("Ambient")));

	Fixture.Definition->Materials = { Fixture.Jazz, Fixture.Ambient };
	Fixture.Definition->PrepareState(State);
	TestEqual(TEXT("목록 순서가 바뀌어도 튼 장르 유지"), State.LoadedMaterialId, FName(TEXT("Ambient")));
	Fixture.Definition->Materials = { Fixture.Ambient, Fixture.Jazz };

	TestTrue(TEXT("가득 찬 같은 장르도 다시 올림"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Ambient));
	TestEqual(TEXT("다시 올려도 같은 장르"), State.LoadedMaterialId, FName(TEXT("Ambient")));

	State.Gauges[0] = 0.6f;
	TestTrue(TEXT("남았어도 다른 장르로 교체"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("새 판은 처음부터"), State.Gauges[0], 1.f);
	TestEqual(TEXT("튼 장르 기록"), State.LoadedMaterialId, FName(TEXT("Jazz")));

	State.Gauges[0] = 0.9f;
	TestTrue(TEXT("많이 남은 같은 장르도 다시 올림"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("많이 남았어도 처음부터"), State.Gauges[0], 1.f);

	State.Gauges[0] = 0.f;
	TestTrue(TEXT("다 튼 같은 장르는 다시 올림"), Fixture.Behavior->UseMaterial(Fixture.MakeContext(), State, *Fixture.Jazz));
	TestEqual(TEXT("다시 처음부터"), State.Gauges[0], 1.f);

	TestEqual(TEXT("올려 둔 판은 가진 판"), State.MaterialStock.FindRef(TEXT("Ambient")), 1);
	TestEqual(TEXT("사지 않은 판은 없음"), State.MaterialStock.FindRef(TEXT("Jazz")), 0);

	//소모품이던 때의 저장: 여러 장 남은 판은 1장으로, 처음부터 가진 판은 다 썼어도 다시 가짐
	FChannelState Old = State;
	Fixture.Ambient->InitialStock = 1;
	Old.LoadedMaterialId = TEXT("Jazz");
	Old.MaterialStock.Add(TEXT("Ambient"), 0);
	Old.MaterialStock.Add(TEXT("Jazz"), 5);
	Fixture.Definition->PrepareState(Old);
	TestEqual(TEXT("처음부터 가진 판 복구"), Old.MaterialStock.FindRef(TEXT("Ambient")), 1);
	TestEqual(TEXT("여러 장은 1장으로"), Old.MaterialStock.FindRef(TEXT("Jazz")), 1);

	State.LoadedMaterialId = TEXT("Removed");
	TestTrue(TEXT("없어진 장르는 첫 장르로 봄"), URecordBehavior::FindLoadedRecord(*Fixture.Definition, State) == Fixture.Ambient);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRecordMultiplierTest, "Streaming24.Record.Multiplier", TestFlags)

bool FRecordMultiplierTest::RunTest(const FString& Parameters)
{
	FRecordFixture Fixture;
	Fixture.State.LoadedMaterialId = TEXT("Jazz");
	Fixture.PhaseWeights[EDayPhase::Night] = 1.f;
	TestEqual(TEXT("잘 맞는 구간"), Fixture.Behavior->GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), 1.4f, 0.001f);

	Fixture.Weather = EStreamWeather::Rain;
	TestEqual(TEXT("구간과 기후가 모두 맞음"), Fixture.Behavior->GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), 1.75f, 0.001f);

	Fixture.State.LoadedMaterialId = TEXT("Ambient");
	TestEqual(TEXT("맞지 않는 장르"), Fixture.Behavior->GetViewerMultiplier(Fixture.MakeContext(), Fixture.State), 1.f, 0.001f);

	TestTrue(TEXT("트는 중인 장르"), Fixture.Behavior->HasChoice(Fixture.MakeContext(), Fixture.State, TEXT("Ambient")));
	TestFalse(TEXT("틀지 않은 장르"), Fixture.Behavior->HasChoice(Fixture.MakeContext(), Fixture.State, TEXT("Jazz")));

	Fixture.State.Gauges[0] = 0.f;
	TestFalse(TEXT("멈춘 판은 트는 중이 아님"), Fixture.Behavior->HasChoice(Fixture.MakeContext(), Fixture.State, TEXT("Ambient")));
	return true;
}

#endif
