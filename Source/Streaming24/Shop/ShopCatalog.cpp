// Fill out your copyright notice in the Description page of Project Settings.

#include "Shop/ShopCatalog.h"
#include "Misc/DataValidation.h"
#include "Shop/ShopItemDefinition.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopCatalog, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopCatalog, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_EDITOR
EDataValidationResult UShopCatalog::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	TSet<FName> ItemIds;

	for (const UShopItemDefinition* Item : Items)
	{
		bool bDuplicated = false;

		if (Item)
		{
			ItemIds.Add(Item->ItemId, &bDuplicated);
		}

		if (!Item || bDuplicated)
		{
			Context.AddError(FText::FromString(Item ? FString::Printf(TEXT("ItemId가 같으면 구매 횟수를 함께 쓰게 됨: %s"), *Item->ItemId.ToString()) : FString(TEXT("Items에 빈 항목이 있음"))));
			Result = EDataValidationResult::Invalid;
		}

		if (Item && Item->RequiredItem && !Items.Contains(Item->RequiredItem))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("먼저 필요한 상품이 목록에 없어 살 수 없음: %s"), *Item->ItemId.ToString())));
			Result = EDataValidationResult::Invalid;
		}
	}

	return Result;
}
#endif
