// Fill out your copyright notice in the Description page of Project Settings.

#include "Shop/ShopSubsystem.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamSettings.h"
#include "Engine/World.h"
#include "Mission/MissionCatalog.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopCatalog.h"
#include "Shop/ShopItemDefinition.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UShopSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();
	const TSoftObjectPtr<UShopCatalog>& Asset = GetDefault<UStreamSettings>()->ShopCatalog;
	Catalog = Asset.LoadSynchronous();
	Missions = UMissionCatalog::Get();

	if (!Catalog)
	{
		DEBUG_LOG(TEXT("상점 목록 에셋을 찾지 못해 판매 항목 없음: %s"), *Asset.ToString());
	}
}

bool UShopSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TConstArrayView<TObjectPtr<UShopItemDefinition>> UShopSubsystem::GetItems() const
{
	return Catalog ? TConstArrayView<TObjectPtr<UShopItemDefinition>>(Catalog->Items) : TConstArrayView<TObjectPtr<UShopItemDefinition>>();
}

const UShopItemDefinition* UShopSubsystem::FindItem(FName ItemId) const
{
	const TObjectPtr<UShopItemDefinition>* Found = GetItems().FindByPredicate([ItemId](const UShopItemDefinition* Item) { return Item && Item->ItemId == ItemId; });
	return Found ? Found->Get() : nullptr;
}

const UChannelShopItem* UShopSubsystem::FindChannelSet(const UChannelDefinition& Channel) const
{
	for (const UShopItemDefinition* Item : GetItems())
	{
		const UChannelShopItem* Set = Cast<UChannelShopItem>(Item);

		if (Set && Set->Channel == &Channel)
		{
			return Set;
		}
	}

	return nullptr;
}

bool UShopSubsystem::HasChannelSet(const UChannelDefinition& Channel) const
{
	const UChannelShopItem* Set = FindChannelSet(Channel);
	return Set ? Set->IsSoldOut(*Progress) : Channel.bOpenAtNewGame;
}

EPurchaseResult UShopSubsystem::CheckPurchase(const UShopItemDefinition& Item) const
{
	//레벨에 채널 공간이 없으면 사도 쓸 수 없으므로 판매하지 않음
	const UBroadcastSimSubsystem* Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();

	if (!Item.Channel || !Simulation || !Simulation->FindStation(Item.Channel->ChannelId))
	{
		return EPurchaseResult::NotUsable;
	}

	const EPurchaseResult Result = ShopTransaction::Check(Item, *Progress);
	return Missions && Progress->GetMissions().bTutorial ? ShopTransaction::ApplyTutorialLimit(Result, Item, Missions->TutorialItems, GetReservedItem(), *Progress) : Result;
}

const UShopItemDefinition* UShopSubsystem::GetReservedItem() const
{
	return Missions ? FindItem(Missions->ReservedItem) : nullptr;
}

EPurchaseResult UShopSubsystem::Purchase(const UShopItemDefinition& Item)
{
	const EPurchaseResult Result = CheckPurchase(Item);
	return Result == EPurchaseResult::Available ? ShopTransaction::Purchase(Item, *Progress) : Result;
}

FChannelModifiers UShopSubsystem::GetModifiers(FName ChannelId) const
{
	return ShopTransaction::CollectModifiers(GetItems(), *Progress, ChannelId);
}
