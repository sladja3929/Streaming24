// Fill out your copyright notice in the Description page of Project Settings.

#include "Shop/ShopTransaction.h"
#include "Data/ChannelDefinition.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopTransaction, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopTransaction, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

EPurchaseResult ShopTransaction::Check(const UShopItemDefinition& Item, const UStreamProgressSubsystem& Progress)
{
	//ItemId가 없으면 횟수를 기록할 수 없어 판매하지 않음
	if (Item.ItemId.IsNone())
	{
		return EPurchaseResult::NotUsable;
	}

	if (Item.IsSoldOut(Progress))
	{
		return EPurchaseResult::SoldOut;
	}

	if (!Item.IsUsable(Progress))
	{
		return EPurchaseResult::NotUsable;
	}

	if (!Item.HasRequiredItem(Progress))
	{
		return EPurchaseResult::RequiredItemMissing;
	}

	if (!Item.HasRequiredAction(Progress))
	{
		return EPurchaseResult::RequiredActionMissing;
	}

	if (!Item.HasStorageRoom(Progress))
	{
		return EPurchaseResult::StorageFull;
	}

	return Progress.GetMoney() >= Item.Price ? EPurchaseResult::Available : EPurchaseResult::NotEnoughMoney;
}

EPurchaseResult ShopTransaction::ApplyTutorialLimit(EPurchaseResult Result, const UShopItemDefinition& Item, TConstArrayView<FName> Allowed, const UShopItemDefinition* Reserved, const UStreamProgressSubsystem& Progress)
{
	if (Result == EPurchaseResult::SoldOut || Result == EPurchaseResult::NotUsable)
	{
		return Result;
	}

	if (!Allowed.Contains(Item.ItemId))
	{
		return EPurchaseResult::TutorialLocked;
	}

	//이미 살 수 없는 금액이면 막아도 남겨 둘 것이 없으므로 땔감은 살 수 있게 둠
	const bool bNeedsReserve = Reserved && Reserved != &Item && !Reserved->IsSoldOut(Progress) && Progress.GetMoney() >= Reserved->Price;
	return Result == EPurchaseResult::Available && bNeedsReserve && Progress.GetMoney() - Item.Price < Reserved->Price ? EPurchaseResult::MoneyReserved : Result;
}

EPurchaseResult ShopTransaction::Purchase(const UShopItemDefinition& Item, UStreamProgressSubsystem& Progress)
{
	const EPurchaseResult Result = Check(Item, Progress);

	if (Result == EPurchaseResult::Available)
	{
		Progress.AddPurchase(Item.ItemId);
		Item.Apply(Progress);
		//돈 변경 알림을 받는 화면이 효과까지 반영된 상태를 읽도록 마지막에 차감
		Progress.AddMoney(-Item.Price);
		DEBUG_LOG(TEXT("구매: %s, 남은 돈 %.2f"), *Item.ItemId.ToString(), Progress.GetMoney());
	}

	return Result;
}

FChannelModifiers ShopTransaction::CollectModifiers(TConstArrayView<TObjectPtr<UShopItemDefinition>> Items, const UStreamProgressSubsystem& Progress, FName ChannelId)
{
	FChannelModifiers Result;

	for (const UShopItemDefinition* Item : Items)
	{
		const FChannelModifiers* Modifiers = Item && Item->Channel && Item->Channel->ChannelId == ChannelId ? Item->GetModifiers() : nullptr;

		if (!Modifiers)
		{
			continue;
		}

		//저장 뒤 MaxPurchases를 줄였어도 현재 한도까지만 적용
		const int32 Purchased = Progress.GetPurchaseCount(Item->ItemId);
		const int32 Applied = Item->MaxPurchases > 0 ? FMath::Min(Purchased, Item->MaxPurchases) : Purchased;

		for (int32 Count = 0; Count < Applied; ++Count)
		{
			Result.Combine(*Modifiers);
			++Result.UpgradeCount;
		}
	}

	return Result;
}
