// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Data/StreamTuningData.h"
#include "Misc/AutomationTest.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopTransaction.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ShopTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	struct FShopFixture
	{
		//월드 없이 진행 상태 객체만 사용
		UStreamProgressSubsystem* Progress = NewObject<UStreamProgressSubsystem>();
		UChannelDefinition* Channel = NewObject<UChannelDefinition>();
		UChannelMaterialDefinition* Material = NewObject<UChannelMaterialDefinition>();

		FShopFixture()
		{
			Material->MaterialId = TEXT("Wood");
			Material->InitialStock = 2;
			Material->RefillAmount = 0.25f;
			Channel->ChannelId = TEXT("Test");
			Channel->Gauges.SetNum(1);
			Channel->Gauges[0].DrainHours = 1.f;
			Channel->Materials.Add(Material);
		}

		template <typename ItemType>
		ItemType* MakeItem(FName ItemId, double Price) const
		{
			ItemType* Item = NewObject<ItemType>();
			Item->ItemId = ItemId;
			Item->Price = Price;
			Item->Channel = Channel;
			return Item;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopPurchaseTest, "Streaming24.Shop.Purchase", ShopTestFlags)

bool FShopPurchaseTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	const UChannelShopItem* Equipment = Fixture.MakeItem<UChannelShopItem>(TEXT("Equipment"), 100.0);
	UMaterialShopItem* Wood = Fixture.MakeItem<UMaterialShopItem>(TEXT("WoodPack"), 30.0);
	Wood->Material = Fixture.Material;
	Wood->Quantity = 5;

	Progress.AddMoney(90.0);
	TestTrue(TEXT("시작 장비가 없으면 재료 구매 불가"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::NotUsable);
	TestTrue(TEXT("돈 부족"), ShopTransaction::Purchase(*Equipment, Progress) == EPurchaseResult::NotEnoughMoney);
	TestEqual(TEXT("실패하면 돈 유지"), Progress.GetMoney(), 90.0);
	TestEqual(TEXT("실패하면 기록 없음"), Progress.GetPurchaseCount(TEXT("Equipment")), 0);

	Progress.AddMoney(50.0);
	TestTrue(TEXT("시작 장비 구매"), ShopTransaction::Purchase(*Equipment, Progress) == EPurchaseResult::Available);
	TestEqual(TEXT("차감"), Progress.GetMoney(), 40.0);
	TestTrue(TEXT("한 번만 구매 가능"), ShopTransaction::Check(*Equipment, Progress) == EPurchaseResult::SoldOut);
	TestTrue(TEXT("구매 기록이 없어도 이미 있는 장비는 다시 팔지 않음"), ShopTransaction::Check(*Fixture.MakeItem<UChannelShopItem>(TEXT("Unrecorded"), 10.0), Progress) == EPurchaseResult::SoldOut);
	TestNull(TEXT("시작 장비를 사도 채널은 열리지 않음"), Progress.FindChannel(TEXT("Test")));
	TestTrue(TEXT("개설할 수 있다고 안내"), Equipment->IsOwnedTextNextStep(Progress) && !Equipment->GetOwnedText(Progress).IsEmpty());

	const FChannelState* State = Progress.FindOpenOrClosedChannel(TEXT("Test"));

	if (!TestNotNull(TEXT("사자마자 쓸 수 있는 장비"), State))
	{
		return false;
	}

	TestEqual(TEXT("초기 재고"), State->MaterialStock.FindRef(TEXT("Wood")), 2);
	TestEqual(TEXT("초기 게이지"), State->Gauges, TArray<float>({ 1.f }));
	TestTrue(TEXT("개설하지 않아도 재료 구매"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::Available);
	TestEqual(TEXT("재고 추가"), Progress.FindOpenOrClosedChannel(TEXT("Test"))->MaterialStock.FindRef(TEXT("Wood")), 7);
	UMaterialShopItem* Unknown = Fixture.MakeItem<UMaterialShopItem>(TEXT("Unknown"), 1.0);
	Unknown->Material = NewObject<UChannelMaterialDefinition>();
	TestTrue(TEXT("채널에서 쓰지 않는 재료는 구매 불가"), ShopTransaction::Purchase(*Unknown, Progress) == EPurchaseResult::NotUsable);
	TestEqual(TEXT("효과 없는 항목에 돈을 쓰지 않음"), Progress.GetMoney(), 10.0);
	TestTrue(TEXT("잔액 부족"), ShopTransaction::Check(*Wood, Progress) == EPurchaseResult::NotEnoughMoney);

	TestTrue(TEXT("개설은 무료이고 사 둔 재료가 이어짐"), Progress.OpenChannel(*Fixture.Channel) && Progress.GetMoney() == 10.0 && Progress.FindChannel(TEXT("Test"))->MaterialStock.FindRef(TEXT("Wood")) == 7);
	TestTrue(TEXT("폐쇄"), Progress.CloseChannel(TEXT("Test")));
	Progress.AddMoney(20.0);
	TestTrue(TEXT("폐쇄 중에도 재료 구매"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::Available && Progress.FindOpenOrClosedChannel(TEXT("Test"))->MaterialStock.FindRef(TEXT("Wood")) == 12);
	TestTrue(TEXT("폐쇄한 뒤에는 개설 안내를 띄우지 않음"), Equipment->GetOwnedText(Progress).IsEmpty());
	TestTrue(TEXT("폐쇄해도 시작 장비는 가진 그대로"), ShopTransaction::Check(*Equipment, Progress) == EPurchaseResult::SoldOut);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopReusableMaterialTest, "Streaming24.Shop.ReusableMaterial", ShopTestFlags)

bool FShopReusableMaterialTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	Fixture.Material->bReusable = true;
	Fixture.Material->InitialStock = 0;
	UMaterialShopItem* Record = Fixture.MakeItem<UMaterialShopItem>(TEXT("Record"), 10.0);
	Record->Material = Fixture.Material;
	Record->Quantity = 5;
	Progress.AddMoney(100.0);

	TestTrue(TEXT("시작 장비가 없으면 구매 불가"), ShopTransaction::Purchase(*Record, Progress) == EPurchaseResult::NotUsable);
	Progress.OpenChannel(*Fixture.Channel);
	TestTrue(TEXT("구매"), ShopTransaction::Purchase(*Record, Progress) == EPurchaseResult::Available);
	TestEqual(TEXT("수량과 관계없이 하나"), Progress.FindChannel(TEXT("Test"))->MaterialStock.FindRef(TEXT("Wood")), 1);
	TestTrue(TEXT("한 번만 구매 가능"), ShopTransaction::Purchase(*Record, Progress) == EPurchaseResult::SoldOut);
	TestEqual(TEXT("거부하면 돈 유지"), Progress.GetMoney(), 90.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopModifierTest, "Streaming24.Shop.Modifiers", ShopTestFlags)

bool FShopModifierTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	Progress.OpenChannel(*Fixture.Channel);
	Progress.AddMoney(1000.0);

	UModifierShopItem* Upgrade = Fixture.MakeItem<UModifierShopItem>(TEXT("Upgrade"), 10.0);
	Upgrade->MaxPurchases = 2;
	Upgrade->Modifiers.DrainTimeMultiplier = 2.f;
	Upgrade->Modifiers.BaseInflowBonus = 5.f;
	Upgrade->Modifiers.ViewerMultiplier = 1.5f;
	const TArray<TObjectPtr<UShopItemDefinition>> Items = { Upgrade, nullptr };

	TestEqual(TEXT("사기 전에는 효과 없음"), ShopTransaction::CollectModifiers(Items, Progress, TEXT("Test")).DrainTimeMultiplier, 1.f);
	Progress.FindChannel(TEXT("Test"))->Freshness = 0.2;
	ShopTransaction::Purchase(*Upgrade, Progress);
	TestEqual(TEXT("업그레이드하면 신선도가 오름"), Progress.FindChannel(TEXT("Test"))->Freshness, 0.2 + UStreamTuningData::Get()->UpgradeFreshnessGain, 0.0001);
	ShopTransaction::Purchase(*Upgrade, Progress);
	TestTrue(TEXT("최대 횟수"), ShopTransaction::Purchase(*Upgrade, Progress) == EPurchaseResult::SoldOut);

	const FChannelModifiers Modifiers = ShopTransaction::CollectModifiers(Items, Progress, TEXT("Test"));
	TestEqual(TEXT("감소 시간 중첩"), Modifiers.DrainTimeMultiplier, 4.f);
	TestEqual(TEXT("유입 중첩"), Modifiers.BaseInflowBonus, 10.f);
	TestEqual(TEXT("업그레이드 수"), Modifiers.UpgradeCount, 2);
	TestEqual(TEXT("다른 채널에는 효과 없음"), ShopTransaction::CollectModifiers(Items, Progress, TEXT("Other")).BaseInflowBonus, 0.f);

	Upgrade->MaxPurchases = 1;
	TestEqual(TEXT("한도를 줄이면 한도까지만 적용"), ShopTransaction::CollectModifiers(Items, Progress, TEXT("Test")).DrainTimeMultiplier, 2.f);

	Fixture.Channel->BaseInflow = 20.f;
	Fixture.Channel->LaunchInflowMultiplier = 1.f;
	FDayPhaseWeights Weights;
	Weights[EDayPhase::Day] = 1.f;
	const FChannelContext Context{ *Fixture.Channel, Weights, EStreamWeather::Clear, Modifiers };
	FChannelState State = *Progress.FindChannel(TEXT("Test"));
	TestEqual(TEXT("목표 시청자"), BroadcastSimulation::CalculateViewerTarget(Context, State).Viewers, 30.0 * 2.25, 0.001);

	FChannelModifiers Penalty;
	Penalty.BaseInflowBonus = -100.f;
	const FChannelContext PenaltyContext{ *Fixture.Channel, Weights, EStreamWeather::Clear, Penalty };
	TestEqual(TEXT("목표 시청자는 0 이상"), BroadcastSimulation::CalculateViewerTarget(PenaltyContext, State).Viewers, 0.0);

	for (int32 Minute = 0; Minute < 60; ++Minute)
	{
		Fixture.Channel->GetBehavior().AdvanceMinute(Context, State);
	}

	TestEqual(TEXT("1시간 뒤 게이지"), State.Gauges[0], 0.75f, 0.001f);
	TestTrue(TEXT("재료 사용"), Fixture.Channel->GetBehavior().UseMaterial(Context, State, *Fixture.Material));
	TestEqual(TEXT("재료로 채운 게이지"), State.Gauges[0], 1.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopRequiredItemTest, "Streaming24.Shop.RequiredItem", ShopTestFlags)

bool FShopRequiredItemTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	UModifierShopItem* Second = Fixture.MakeItem<UModifierShopItem>(TEXT("Second"), 10.0);
	UModifierShopItem* Third = Fixture.MakeItem<UModifierShopItem>(TEXT("Third"), 20.0);
	Third->RequiredItem = Second;

	TestTrue(TEXT("시작 장비가 없으면 장비부터 안내"), ShopTransaction::Check(*Third, Progress) == EPurchaseResult::NotUsable);
	Progress.OpenChannel(*Fixture.Channel);
	TestTrue(TEXT("돈이 없어도 앞 단계부터 안내"), ShopTransaction::Check(*Third, Progress) == EPurchaseResult::RequiredItemMissing);

	Progress.AddMoney(100.0);
	TestTrue(TEXT("앞 단계 없이는 구매 불가"), ShopTransaction::Purchase(*Third, Progress) == EPurchaseResult::RequiredItemMissing);
	TestEqual(TEXT("거부하면 돈 유지"), Progress.GetMoney(), 100.0);
	TestEqual(TEXT("거부하면 기록 없음"), Progress.GetPurchaseCount(TEXT("Third")), 0);

	TestTrue(TEXT("앞 단계 구매"), ShopTransaction::Purchase(*Second, Progress) == EPurchaseResult::Available);
	TestTrue(TEXT("다음 단계 구매"), ShopTransaction::Purchase(*Third, Progress) == EPurchaseResult::Available);
	TestTrue(TEXT("산 뒤에는 구매 완료"), ShopTransaction::Check(*Third, Progress) == EPurchaseResult::SoldOut);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopRequiredActionTest, "Streaming24.Shop.RequiredAction", ShopTestFlags)

bool FShopRequiredActionTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	UMaterialShopItem* Wood = Fixture.MakeItem<UMaterialShopItem>(TEXT("WoodPack"), 30.0);
	Wood->Material = Fixture.Material;
	Wood->RequiredAction = TEXT("Chop");
	Wood->RequiredActionCount = 5;
	Progress.OpenChannel(*Fixture.Channel);

	TestTrue(TEXT("돈이 없어도 먼저 할 행동부터 안내"), ShopTransaction::Check(*Wood, Progress) == EPurchaseResult::RequiredActionMissing);
	Progress.AddMoney(100.0);
	Progress.FindChannel(TEXT("Test"))->ActionCounts.Add(TEXT("Chop"), 4);
	TestTrue(TEXT("횟수가 모자라면 구매 불가"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::RequiredActionMissing);
	TestEqual(TEXT("거부하면 돈 유지"), Progress.GetMoney(), 100.0);

	Progress.FindChannel(TEXT("Test"))->ActionCounts.Add(TEXT("Chop"), 5);
	TestTrue(TEXT("횟수를 채우면 구매"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::Available);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopTutorialTest, "Streaming24.Shop.TutorialLimit", ShopTestFlags)

bool FShopTutorialTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	Progress.OpenChannel(*Fixture.Channel);
	const UModifierShopItem* Set = Fixture.MakeItem<UModifierShopItem>(TEXT("Set"), 120.0);
	const UModifierShopItem* Other = Fixture.MakeItem<UModifierShopItem>(TEXT("Other"), 10.0);
	UMaterialShopItem* Wood = Fixture.MakeItem<UMaterialShopItem>(TEXT("WoodPack"), 8.0);
	Wood->Material = Fixture.Material;
	const TArray<FName> Allowed = { TEXT("Set"), TEXT("WoodPack") };
	const auto Check = [&](const UShopItemDefinition& Item) { return ShopTransaction::ApplyTutorialLimit(ShopTransaction::Check(Item, Progress), Item, Allowed, Set, Progress); };

	Progress.AddMoney(128.0);
	TestTrue(TEXT("목록에 없으면 잠김"), Check(*Other) == EPurchaseResult::TutorialLocked);
	TestTrue(TEXT("값이 남으면 구매"), Check(*Wood) == EPurchaseResult::Available);
	Progress.AddMoney(-1.0);
	TestTrue(TEXT("값이 모자라게 되면 막음"), Check(*Wood) == EPurchaseResult::MoneyReserved);
	TestTrue(TEXT("남겨 둔 항목은 구매 가능"), Check(*Set) == EPurchaseResult::Available);
	Progress.AddMoney(-8.0);
	TestTrue(TEXT("이미 모자라면 막지 않음"), Check(*Wood) == EPurchaseResult::Available);
	Progress.AddMoney(8.0);

	ShopTransaction::Purchase(*Set, Progress);
	Progress.AddMoney(1.0);
	TestTrue(TEXT("산 뒤에는 값을 남기지 않음"), Check(*Wood) == EPurchaseResult::Available);
	TestTrue(TEXT("산 항목은 구매 완료로 표시"), Check(*Set) == EPurchaseResult::SoldOut);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopStorageRoomTest, "Streaming24.Shop.StorageRoom", ShopTestFlags)

bool FShopStorageRoomTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	Fixture.Material->MaxStock = 12;
	UMaterialShopItem* Wood = Fixture.MakeItem<UMaterialShopItem>(TEXT("WoodPack"), 30.0);
	Wood->Material = Fixture.Material;
	Wood->Quantity = 5;
	Progress.OpenChannel(*Fixture.Channel);
	int32& Stock = Progress.FindChannel(TEXT("Test"))->MaterialStock.FindChecked(TEXT("Wood"));

	Stock = 8;
	TestTrue(TEXT("돈이 없어도 자리 부족부터 안내"), ShopTransaction::Check(*Wood, Progress) == EPurchaseResult::StorageFull);
	Progress.AddMoney(100.0);
	TestTrue(TEXT("묶음이 다 들어가지 않으면 구매 불가"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::StorageFull);
	TestEqual(TEXT("거부하면 재고 유지"), Stock, 8);

	Stock = 7;
	TestTrue(TEXT("딱 맞으면 구매"), ShopTransaction::Purchase(*Wood, Progress) == EPurchaseResult::Available);
	TestEqual(TEXT("상한까지 참"), Stock, 12);

	//상한이 없던 때의 저장
	Stock = 30;
	Fixture.Channel->PrepareState(*Progress.FindChannel(TEXT("Test")));
	TestEqual(TEXT("상한을 넘는 옛 재고는 줄이지 않음"), Progress.FindChannel(TEXT("Test"))->MaterialStock.FindRef(TEXT("Wood")), 30);
	TestTrue(TEXT("상한 아래로 내려갈 때까지 구매 불가"), ShopTransaction::Check(*Wood, Progress) == EPurchaseResult::StorageFull);

	Fixture.Material->MaxStock = 0;
	TestTrue(TEXT("0이면 제한 없음"), ShopTransaction::Check(*Wood, Progress) == EPurchaseResult::Available);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopDecorTest, "Streaming24.Shop.Decor", ShopTestFlags)

bool FShopDecorTest::RunTest(const FString& Parameters)
{
	const FShopFixture Fixture;
	UStreamProgressSubsystem& Progress = *Fixture.Progress;
	Progress.OpenChannel(*Fixture.Channel);
	Progress.AddMoney(1000.0);

	UDecorShopItem* Candle = Fixture.MakeItem<UDecorShopItem>(TEXT("Candle"), 10.0);
	Candle->Modifiers.BaseInflowBonus = 5.f;
	Candle->Modifiers.PhaseMultipliers.Night = 1.5f;
	UDecorShopItem* Kitten = Fixture.MakeItem<UDecorShopItem>(TEXT("Kitten"), 10.0);
	Kitten->Modifiers.BaseInflowBonus = 8.f;
	Kitten->Modifiers.PhaseMultipliers.Night = 0.5f;
	const TArray<TObjectPtr<UShopItemDefinition>> Items = { Candle, Kitten };

	TestFalse(TEXT("사기 전에는 놓이지 않음"), Candle->IsPlaced(Progress));
	Candle->SetPlaced(Progress, true);
	Candle->SetPlaced(Progress, false);
	TestTrue(TEXT("사지 않은 물건은 놓거나 치울 수 없음"), !Candle->IsPlaced(Progress) && Progress.FindChannel(TEXT("Test"))->HiddenDecor.IsEmpty());

	TArray<FName> Purchased;
	Progress.OnItemPurchased.AddLambda([&Purchased](FName ItemId) { Purchased.Add(ItemId); });
	TestTrue(TEXT("캔들 구매"), ShopTransaction::Purchase(*Candle, Progress) == EPurchaseResult::Available);
	TestTrue(TEXT("구매 알림은 한 번"), Purchased.Num() == 1 && Purchased[0] == Candle->ItemId);
	TestTrue(TEXT("사면 바로 놓임"), Candle->IsPlaced(Progress));
	TestTrue(TEXT("한 번만 구매 가능"), ShopTransaction::Purchase(*Candle, Progress) == EPurchaseResult::SoldOut);
	TestEqual(TEXT("사지 못하면 알리지 않음"), Purchased.Num(), 1);

	const FChannelModifiers CandleModifiers = ShopTransaction::CollectModifiers(Items, Progress, TEXT("Test"));
	TestEqual(TEXT("산 물건의 유입"), CandleModifiers.BaseInflowBonus, 5.f);

	Fixture.Channel->BaseInflow = 20.f;
	Fixture.Channel->LaunchInflowMultiplier = 1.f;
	FDayPhaseWeights Weights;
	Weights[EDayPhase::Night] = 1.f;
	const FChannelContext Context{ *Fixture.Channel, Weights, EStreamWeather::Clear, CandleModifiers };
	TestEqual(TEXT("밤 배율"), BroadcastSimulation::CalculateViewerTarget(Context, *Progress.FindChannel(TEXT("Test"))).Viewers, 25.0 * 1.5, 0.001);

	ShopTransaction::Purchase(*Kitten, Progress);
	TestTrue(TEXT("다른 물건을 사도 그대로 놓여 있음"), Candle->IsPlaced(Progress) && Kitten->IsPlaced(Progress));

	Candle->SetPlaced(Progress, false);
	TestFalse(TEXT("치우기"), Candle->IsPlaced(Progress));
	TestTrue(TEXT("다른 물건은 그대로"), Kitten->IsPlaced(Progress));
	TestTrue(TEXT("치운 물건은 다시 살 수 없음"), ShopTransaction::Purchase(*Candle, Progress) == EPurchaseResult::SoldOut);

	const FChannelModifiers BothModifiers = ShopTransaction::CollectModifiers(Items, Progress, TEXT("Test"));
	TestEqual(TEXT("치워도 유입 유지"), BothModifiers.BaseInflowBonus, 13.f);
	TestEqual(TEXT("치워도 밤 배율 유지"), BothModifiers.PhaseMultipliers.Night, 0.75f, 0.001f);

	Candle->SetPlaced(Progress, true);
	TestTrue(TEXT("다시 놓기"), Candle->IsPlaced(Progress));

	Progress.GetMissions().bTutorial = false;
	TestTrue(TEXT("폐쇄해도 놓인 그대로"), Progress.CloseChannel(TEXT("Test")) && Candle->IsPlaced(Progress));
	Candle->SetPlaced(Progress, false);
	TestFalse(TEXT("폐쇄한 동안에도 치울 수 있음"), Candle->IsPlaced(Progress));
	TestTrue(TEXT("재개설해도 치운 그대로"), Progress.OpenChannel(*Fixture.Channel) && !Candle->IsPlaced(Progress));
	return true;
}

#endif
