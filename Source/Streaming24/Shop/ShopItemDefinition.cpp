// Fill out your copyright notice in the Description page of Project Settings.

#include "Shop/ShopItemDefinition.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Data/StreamTuningData.h"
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
	return Channel && Progress.FindOpenOrClosedChannel(Channel->ChannelId);
}

bool UShopItemDefinition::HasRequiredItem(const UStreamProgressSubsystem& Progress) const
{
	return !RequiredItem || Progress.GetPurchaseCount(RequiredItem->ItemId) > 0;
}

int32 UShopItemDefinition::GetActionCount(const UStreamProgressSubsystem& Progress) const
{
	const FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;
	return State ? State->ActionCounts.FindRef(RequiredAction) : 0;
}

bool UShopItemDefinition::HasRequiredAction(const UStreamProgressSubsystem& Progress) const
{
	return RequiredAction.IsNone() || GetActionCount(Progress) >= RequiredActionCount;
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

	if (!RequiredAction.IsNone() && RequiredActionName.IsEmpty())
	{
		Context.AddError(FText::FromString(TEXT("RequiredActionName이 비어 있으면 해금 조건을 안내할 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	//앞 단계를 따라가다 이미 본 항목이 나오면 어느 것도 살 수 없음
	TSet<const UShopItemDefinition*> Visited;

	for (const UShopItemDefinition* Item = this; Item; Item = Item->RequiredItem)
	{
		bool bAlreadyVisited = false;
		Visited.Add(Item, &bAlreadyVisited);

		if (bAlreadyVisited)
		{
			Context.AddError(FText::FromString(TEXT("RequiredItem이 서로를 가리켜 살 수 없음")));
			Result = EDataValidationResult::Invalid;
			break;
		}
	}

	return Result;
}
#endif

bool UMaterialShopItem::IsSoldOut(const UStreamProgressSubsystem& Progress) const
{
	if (!Material || !Material->bReusable)
	{
		return Super::IsSoldOut(Progress);
	}

	//산 횟수가 아니라 지금 가졌는지로 판단해, 처음부터 가진 재료도 다시 팔지 않음
	const FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;
	return State && State->MaterialStock.FindRef(Material->MaterialId) > 0;
}

bool UMaterialShopItem::IsUsable(const UStreamProgressSubsystem& Progress) const
{
	//채널에서 쓰지 않는 재료는 꺼낼 곳이 없으므로 판매하지 않음
	return Super::IsUsable(Progress) && Material && Channel->Materials.Contains(Material);
}

bool UMaterialShopItem::HasStorageRoom(const UStreamProgressSubsystem& Progress) const
{
	const FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;
	return !State || !Material || Material->bReusable || Material->HasRoom(State->MaterialStock.FindRef(Material->MaterialId), Quantity);
}

void UMaterialShopItem::Apply(UStreamProgressSubsystem& Progress) const
{
	FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;

	if (State && Material)
	{
		int32& Stock = State->MaterialStock.FindOrAdd(Material->MaterialId);
		Stock = Material->bReusable ? 1 : Stock + Quantity;
	}
}

FText UMaterialShopItem::GetOwnedText(const UStreamProgressSubsystem& Progress) const
{
	const FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;

	if (!State || !Material || Material->bReusable)
	{
		return FText::GetEmpty();
	}

	const int32 Stock = State->MaterialStock.FindRef(Material->MaterialId);
	return FText::Format(LOCTEXT("Stock", "재고 {0}"), Material->GetStockText(Stock));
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

	if (Material && !Material->bReusable && !Material->HasRoom(0, Quantity))
	{
		Context.AddError(FText::FromString(TEXT("Quantity가 재료의 MaxStock보다 많아 보관함이 비어 있어도 살 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

bool UChannelShopItem::IsSoldOut(const UStreamProgressSubsystem& Progress) const
{
	return Super::IsSoldOut(Progress) || (Channel && Progress.FindOpenOrClosedChannel(Channel->ChannelId));
}

bool UChannelShopItem::IsUsable(const UStreamProgressSubsystem& Progress) const
{
	return Channel && !Channel->ChannelId.IsNone();
}

void UChannelShopItem::Apply(UStreamProgressSubsystem& Progress) const
{
	Progress.AddEquipment(*Channel);
}

FText UChannelShopItem::GetOwnedText(const UStreamProgressSubsystem& Progress) const
{
	return IsOwnedTextNextStep(Progress) ? LOCTEXT("ReadyToOpen", "방송 화면에서 채널을 개설할 수 있습니다") : FText::GetEmpty();
}

bool UChannelShopItem::IsOwnedTextNextStep(const UStreamProgressSubsystem& Progress) const
{
	//장비는 채널과 따로이므로 한 번 개설한 뒤에는 폐쇄해도 다시 알리지 않음
	const FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;
	return State && State->bNeverOpened;
}

#if WITH_EDITOR
EDataValidationResult UChannelShopItem::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	//장비를 가졌는지는 세트를 다 샀는지로 판단
	if (MaxPurchases != 1)
	{
		Context.AddError(FText::FromString(TEXT("채널 세트는 한 번만 사므로 MaxPurchases는 1이어야 함")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

void UModifierShopItem::Apply(UStreamProgressSubsystem& Progress) const
{
	if (FChannelState* State = Channel ? Progress.FindChannel(Channel->ChannelId) : nullptr)
	{
		BroadcastSimulation::RaiseFreshness(*State, UStreamTuningData::Get()->UpgradeFreshnessGain);
	}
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
