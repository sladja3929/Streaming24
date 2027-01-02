// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PurchaseText.h"
#include "Data/ChannelDefinition.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"
#include "Shop/ShopTransaction.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPurchaseText, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPurchaseText, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "PurchaseText"

FText PurchaseText::Reason(const UShopItemDefinition& Item, EPurchaseResult Result, const UShopSubsystem& Shop, const UStreamProgressSubsystem& Progress)
{
	switch (Result)
	{
	case EPurchaseResult::RequiredItemMissing:
		return FText::Format(LOCTEXT("RequiredItem", "{0}|hpp(을,를) 먼저 구매해 주세요"), Item.RequiredItem->DisplayName);
	case EPurchaseResult::RequiredActionMissing:
		return FText::Format(LOCTEXT("RequiredAction", "{0} {1}/{2}"), Item.RequiredActionName, Item.GetActionCount(Progress), Item.RequiredActionCount);
	case EPurchaseResult::TutorialLocked:
		return LOCTEXT("TutorialLocked", "튜토리얼을 마치면 살 수 있습니다");
	case EPurchaseResult::MoneyReserved:
		return FText::Format(LOCTEXT("MoneyReserved", "{0} 살 돈을 남겨 주세요"), Shop.GetReservedItem()->DisplayName);
	case EPurchaseResult::NotUsable:
		if (!Item.Channel || Progress.FindOpenOrClosedChannel(Item.Channel->ChannelId))
		{
			return FText::GetEmpty();
		}

		//시작 장비 세트를 사야 나머지 항목을 살 수 있음
		if (const UChannelShopItem* Set = Shop.FindChannelSet(*Item.Channel); Set && Set != &Item)
		{
			return FText::Format(LOCTEXT("RequiredSet", "{0}|hpp(을,를) 먼저 구매해 주세요"), Set->DisplayName);
		}

		return FText::GetEmpty();
	default:
		return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE
