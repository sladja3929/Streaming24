//Fill out your copyright notice in the Description page of Project Settings.

#include "Shop/DecorShopItem.h"
#include "Data/ChannelDefinition.h"
#include "Misc/DataValidation.h"
#include "Progress/StreamProgressSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogDecorShopItem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogDecorShopItem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "DecorShopItem"

bool UDecorShopItem::IsOwned(const UStreamProgressSubsystem& Progress) const
{
	return Progress.GetPurchaseCount(ItemId) > 0;
}

bool UDecorShopItem::IsPlaced(const UStreamProgressSubsystem& Progress) const
{
	const FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;
	return State && IsOwned(Progress) && !State->HiddenDecor.Contains(ItemId);
}

void UDecorShopItem::SetPlaced(UStreamProgressSubsystem& Progress, bool bPlaced) const
{
	FChannelState* State = Channel ? Progress.FindOpenOrClosedChannel(Channel->ChannelId) : nullptr;

	if (!State || !IsOwned(Progress))
	{
		return;
	}

	if (bPlaced)
	{
		State->HiddenDecor.Remove(ItemId);
	}
	else
	{
		State->HiddenDecor.Add(ItemId);
	}

	DEBUG_LOG(TEXT("꾸미기 %s: %s"), bPlaced ? TEXT("놓기") : TEXT("치우기"), *ItemId.ToString());
}

FText UDecorShopItem::GetOwnedText(const UStreamProgressSubsystem& Progress) const
{
	if (!IsOwned(Progress))
	{
		return FText::GetEmpty();
	}

	return IsPlaced(Progress) ? LOCTEXT("Placed", "놓여 있음") : LOCTEXT("Hidden", "치워 둠 (효과는 유지)");
}

#if WITH_EDITOR
EDataValidationResult UDecorShopItem::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!Mesh)
	{
		Context.AddError(FText::FromString(TEXT("Mesh가 없으면 사도 보이지 않음")));
		Result = EDataValidationResult::Invalid;
	}

	if (MaxPurchases != 1)
	{
		Context.AddError(FText::FromString(TEXT("꾸미기는 한 번만 사므로 MaxPurchases는 1이어야 함")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
