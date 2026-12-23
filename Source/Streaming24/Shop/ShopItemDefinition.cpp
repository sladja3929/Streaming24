// Fill out your copyright notice in the Description page of Project Settings.

#include "Shop/ShopItemDefinition.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Misc/DataValidation.h"
#include "Progress/StreamProgressSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopItemDefinition, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopItemDefinition, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ShopItem"

UChannelShopItem::UChannelShopItem()
{
	MaxPurchases = 1;
}

UModifierShopItem::UModifierShopItem()
{
	MaxPurchases = 1;
}

bool UShopItemDefinition::IsSoldOut(const UStreamProgressSubsystem& Progress) const
{
	return MaxPurchases > 0 && Progress.GetPurchaseCount(ItemId) >= MaxPurchases;
}

bool UShopItemDefinition::IsUsable(const UStreamProgressSubsystem& Progress) const
{
	return Channel && Progress.FindChannel(Channel->ChannelId);
}

FText UShopItemDefinition::GetOwnedText(const UStreamProgressSubsystem& Progress) const
{
	return MaxPurchases > 1 ? FText::Format(LOCTEXT("Level", "{0}/{1}단계"), Progress.GetPurchaseCount(ItemId), MaxPurchases) : FText::GetEmpty();
}

#if WITH_EDITOR
EDataValidationResult UShopItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (ItemId.IsNone())
	{
		Context.AddError(FText::FromString(TEXT("ItemId가 비어 있으면 구매 기록을 저장할 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	if (!Channel)
	{
		Context.AddError(FText::FromString(TEXT("Channel이 없으면 살 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

bool UMaterialShopItem::IsUsable(const UStreamProgressSubsystem& Progress) const
{
	//채널에서 쓰지 않는 재료는 꺼낼 곳이 없으므로 판매하지 않음
	return Super::IsUsable(Progress) && Material && Channel->Materials.Contains(Material);
}

void UMaterialShopItem::Apply(UStreamProgressSubsystem& Progress) const
{
	FChannelState* State = Channel ? Progress.FindChannel(Channel->ChannelId) : nullptr;

	if (State && Material)
	{
		State->MaterialStock.FindOrAdd(Material->MaterialId) += Quantity;
	}
}

FText UMaterialShopItem::GetOwnedText(const UStreamProgressSubsystem& Progress) const
{
	const FChannelState* State = Channel ? Progress.FindChannel(Channel->ChannelId) : nullptr;
	return State && Material ? FText::Format(LOCTEXT("Stock", "재고 {0}개"), State->MaterialStock.FindRef(Material->MaterialId)) : FText::GetEmpty();
}

#if WITH_EDITOR
EDataValidationResult UMaterialShopItem::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!Material || (Channel && !Channel->Materials.Contains(Material)))
	{
		Context.AddError(FText::FromString(TEXT("Material은 Channel의 Materials에 있는 재료여야 함")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

bool UChannelShopItem::IsSoldOut(const UStreamProgressSubsystem& Progress) const
{
	return Channel && Progress.FindChannel(Channel->ChannelId);
}

bool UChannelShopItem::IsUsable(const UStreamProgressSubsystem& Progress) const
{
	return Channel && !Channel->ChannelId.IsNone();
}

void UChannelShopItem::Apply(UStreamProgressSubsystem& Progress) const
{
	if (Channel)
	{
		Progress.OpenChannel(*Channel);
	}
}

FText UChannelShopItem::GetOwnedText(const UStreamProgressSubsystem& Progress) const
{
	return Channel && Progress.FindChannel(Channel->ChannelId) ? LOCTEXT("Opened", "개설됨") : FText::GetEmpty();
}

#if WITH_EDITOR
EDataValidationResult UModifierShopItem::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (MaxPurchases <= 0)
	{
		Context.AddError(FText::FromString(TEXT("보정이 끝없이 겹치지 않도록 MaxPurchases는 1 이상이어야 함")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
