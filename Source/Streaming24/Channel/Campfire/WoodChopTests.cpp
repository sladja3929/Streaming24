//Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Channel/Campfire/CampfireStation.h"
#include "Channel/Campfire/WoodChop.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/FirewoodBlockDefinition.h"
#include "Data/FirewoodDefinition.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"
#include "Shop/ShopItemDefinition.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWoodChopTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWoodChopTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags WoodChopTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	const FVector2D RightHalf = FWoodChop::HalfCenter;
	const FVector2D LeftHalf(-FWoodChop::HalfCenter.X, FWoodChop::HalfCenter.Y);
	const FVector2D EdgeOffset(0.8, 0.);

	struct FFirewoodFixture
	{
		UChannelDefinition* Channel = NewObject<UChannelDefinition>();
		UFirewoodDefinition* Firewood = NewObject<UFirewoodDefinition>();
		UFirewoodBlockDefinition* Block = NewObject<UFirewoodBlockDefinition>();
		FChannelState State;

		FFirewoodFixture()
		{
			Firewood->MaterialId = TEXT("Firewood");
			Firewood->InitialStock = 3;
			Firewood->MaxStock = 12;
			Block->MaterialId = TEXT("Block");
			Block->Firewood = Firewood;
			Channel->ChannelId = TEXT("Campfire");
			Channel->Gauges.SetNum(1);
			Channel->Materials = { Firewood, Block };
			Channel->PrepareState(State);
		}

		int32 GetStock(FName MaterialId) const { return State.MaterialStock.FindRef(MaterialId); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWoodChopOrderTest, "Streaming24.Campfire.ChopOrder", WoodChopTestFlags)

bool FWoodChopOrderTest::RunTest(const FString& Parameters)
{
	FWoodChop Chop;
	TestTrue(TEXT("첫 타에 반으로"), Chop.Strike(FVector2D::ZeroVector).Result == EWoodChopResult::Halved);
	const FWoodChopStrike Right = Chop.Strike(RightHalf);
	TestTrue(TEXT("오른쪽 반쪽"), Right.Result == EWoodChopResult::Quartered && Right.Half == 1);
	TestFalse(TEXT("반쪽이 남으면 끝나지 않음"), Chop.IsFinished());
	TestTrue(TEXT("이미 쪼갠 자리는 맞지 않음"), Chop.Strike(RightHalf).Result == EWoodChopResult::Missed);
	const FWoodChopStrike Left = Chop.Strike(LeftHalf);
	TestTrue(TEXT("왼쪽 반쪽"), Left.Result == EWoodChopResult::Quartered && Left.Half == 0);
	TestTrue(TEXT("세 타에 끝"), Chop.IsFinished());

	FWoodChop Oak(1);
	TestTrue(TEXT("단단한 나무는 첫 타에 금만 감"), Oak.Strike(FVector2D::ZeroVector).Result == EWoodChopResult::Cracked);
	TestTrue(TEXT("두 번째 타에 반으로"), Oak.Strike(FVector2D::ZeroVector).Result == EWoodChopResult::Halved);
	Oak.Strike(LeftHalf);
	Oak.Strike(RightHalf);
	TestTrue(TEXT("네 타에 끝"), Oak.IsFinished());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWoodChopEdgeTest, "Streaming24.Campfire.ChopEdge", WoodChopTestFlags)

bool FWoodChopEdgeTest::RunTest(const FString& Parameters)
{
	FWoodChop Chop;
	TestTrue(TEXT("나무 밖은 빗나감"), Chop.Strike(FVector2D(3., 0.)).Result == EWoodChopResult::Missed);
	TestFalse(TEXT("빗나가면 금이 가지 않음"), Chop.IsBlockCracked());
	TestTrue(TEXT("가장자리는 금만 감"), Chop.Strike(EdgeOffset).Result == EWoodChopResult::Cracked);
	TestTrue(TEXT("금이 간 토막은 가장자리를 쳐도 갈라짐"), Chop.Strike(EdgeOffset).Result == EWoodChopResult::Halved);

	const FWoodChopStrike Edge = Chop.Strike(RightHalf + EdgeOffset);
	TestTrue(TEXT("반쪽도 가장자리는 금만 감"), Edge.Result == EWoodChopResult::Cracked && Edge.Half == 1);
	TestFalse(TEXT("다른 반쪽에는 금이 가지 않음"), Chop.IsHalfCracked(0));
	TestTrue(TEXT("한 번 더 치면 갈라짐"), Chop.Strike(RightHalf + EdgeOffset).Result == EWoodChopResult::Quartered);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFirewoodBlockStockTest, "Streaming24.Campfire.BlockStock", WoodChopTestFlags)

bool FFirewoodBlockStockTest::RunTest(const FString& Parameters)
{
	FFirewoodFixture Fixture;
	const UFirewoodBlockDefinition& Block = *Fixture.Block;
	FChannelState& State = Fixture.State;
	TestEqual(TEXT("절단목은 0개로 시작"), Fixture.GetStock(TEXT("Block")), 0);
	TestFalse(TEXT("절단목이 없으면 바꾸지 않음"), Block.Finish(State));
	TestEqual(TEXT("팬 횟수도 그대로"), State.ActionCounts.FindRef(UFirewoodBlockDefinition::ChopActionName), 0);

	State.MaterialStock.Add(TEXT("Block"), 2);
	TestTrue(TEXT("패기"), Block.Finish(State));
	TestEqual(TEXT("절단목 1개 줄어듦"), Fixture.GetStock(TEXT("Block")), 1);
	TestEqual(TEXT("쪼갬목 4개 늘어남"), Fixture.GetStock(TEXT("Firewood")), 7);
	TestEqual(TEXT("팬 횟수"), State.ActionCounts.FindRef(UFirewoodBlockDefinition::ChopActionName), 1);

	State.MaterialStock.Add(TEXT("Firewood"), 8);
	TestTrue(TEXT("딱 들어갈 자리"), Block.HasRoomForPieces(State));
	State.MaterialStock.Add(TEXT("Firewood"), 9);
	TestFalse(TEXT("한 자리라도 모자라면 자리 없음"), Block.HasRoomForPieces(State));

	State.Gauges[0] = 0.f;
	const FDayPhaseWeights Weights;
	const FChannelContext Context{ *Fixture.Channel, Weights, EStreamWeather::Clear, FChannelModifiers() };
	TestFalse(TEXT("절단목은 불에 넣을 수 없음"), Fixture.Channel->GetBehavior().UseMaterial(Context, State, Block));
	TestTrue(TEXT("쪼갬목은 넣을 수 있음"), Fixture.Channel->GetBehavior().UseMaterial(Context, State, *Fixture.Firewood));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampfireFreePackTest, "Streaming24.Campfire.FreePack", WoodChopTestFlags)

bool FCampfireFreePackTest::RunTest(const FString& Parameters)
{
	FFirewoodFixture Fixture;
	FChannelState& State = Fixture.State;
	State.MaterialStock.Add(TEXT("Firewood"), 0);
	State.Gauges[0] = 0.f;

	TestTrue(TEXT("돈도 장작도 없이 꺼지면 받음"), ACampfireStation::NeedsFreePack(*Fixture.Channel, State, 0, 39.0, 40.0));
	TestFalse(TEXT("살 돈이 있으면 받지 않음"), ACampfireStation::NeedsFreePack(*Fixture.Channel, State, 0, 40.0, 40.0));

	State.Gauges[0] = 0.1f;
	TestFalse(TEXT("불이 남아 있으면 받지 않음"), ACampfireStation::NeedsFreePack(*Fixture.Channel, State, 0, 0.0, 40.0));

	State.Gauges[0] = 0.f;
	State.MaterialStock.Add(TEXT("Block"), 1);
	TestFalse(TEXT("절단목이 있으면 받지 않음"), ACampfireStation::NeedsFreePack(*Fixture.Channel, State, 0, 0.0, 40.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCampfireLogSlotTest, "Streaming24.Campfire.LogSlot", WoodChopTestFlags)

bool FCampfireLogSlotTest::RunTest(const FString& Parameters)
{
	//아래 자리 0은 오래 남고, 위쪽 자리 1·2는 먼저 타서 사라짐
	TArray<FCampfireLogSlot> Slots;
	Slots.SetNum(3);
	Slots[0].BurnStart = 0.6f;
	Slots[0].BurnEnd = 0.f;
	Slots[1].BurnStart = 0.9f;
	Slots[1].BurnEnd = 0.5f;
	Slots[1].Transform.SetLocation(FVector(0., 0., 10.));
	Slots[2].BurnStart = 1.f;
	Slots[2].BurnEnd = 0.6f;
	Slots[2].Transform.SetLocation(FVector(0., 0., 15.));

	TestEqual(TEXT("다 타서 빈 자리를 먼저 채움"), ACampfireStation::FindLogSlot(Slots, 0.3f, 0.65f, {}), 1);
	TestEqual(TEXT("옮기는 중인 장작의 자리는 피함"), ACampfireStation::FindLogSlot(Slots, 0.3f, 0.65f, { 1 }), 2);
	TestEqual(TEXT("빈 자리가 없으면 가장 많이 되살아나는 자리"), ACampfireStation::FindLogSlot(Slots, 0.7f, 1.f, {}), 2);
	TestEqual(TEXT("되살아날 자리가 없으면 위쪽 자리"), ACampfireStation::FindLogSlot(Slots, 1.f, 1.f, {}), 2);
	TestEqual(TEXT("남은 자리가 없으면 없음"), ACampfireStation::FindLogSlot(Slots, 0.3f, 0.65f, { 0, 1, 2 }), static_cast<int32>(INDEX_NONE));

	//장작 둘을 연달아 넣음: 앞의 것(0.3→0.65)은 자리 1, 뒤의 것(0.65→1)은 자리 2
	const TArray<int32> FirstOnly = { 1 };
	const TArray<int32> SecondOnly = { 2 };
	const TArray<int32> FirstAndEmpty = { 1, 2 };
	TestTrue(TEXT("놓인 자리와 함께 다시 보이는 빈 자리에 수종을 입힘"), ACampfireStation::FindSpeciesSlots(Slots, 0.3f, 0.65f, 1, {}) == FirstAndEmpty);
	TestTrue(TEXT("뒤의 장작이 옮겨지는 중이거나 먼저 놓였으면 그 자리는 그대로"), ACampfireStation::FindSpeciesSlots(Slots, 0.3f, 0.65f, 1, { 2 }) == FirstOnly);
	TestTrue(TEXT("뒤의 장작이 놓여도 타다 남은 장작과 앞의 장작은 그대로"), ACampfireStation::FindSpeciesSlots(Slots, 0.65f, 1.f, 2, {}) == SecondOnly);
	return true;
}

#endif
