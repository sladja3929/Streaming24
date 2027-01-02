// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Shop/ShopTransaction.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShopSubsystem.generated.h"

class UChannelDefinition;
class UChannelShopItem;
class UMissionCatalog;
class UShopCatalog;

//상점 목록과 구매 진입점. 구매 기록은 UStreamProgressSubsystem에 보관
UCLASS()
class STREAMING24_API UShopSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	TConstArrayView<TObjectPtr<UShopItemDefinition>> GetItems() const;

	//없으면 nullptr
	const UShopItemDefinition* FindItem(FName ItemId) const;

	//채널의 시작 장비를 파는 세트. 장비를 처음부터 가져 팔지 않는 채널이면 nullptr
	const UChannelShopItem* FindChannelSet(const UChannelDefinition& Channel) const;

	//채널의 시작 장비를 가졌는지 여부. 샀거나 처음부터 있는 채널이면 true
	bool HasChannelSet(const UChannelDefinition& Channel) const;

	//튜토리얼 동안의 제한도 포함
	EPurchaseResult CheckPurchase(const UShopItemDefinition& Item) const;

	//튜토리얼 동안 값을 남겨 두어야 하는 항목. 없으면 nullptr
	const UShopItemDefinition* GetReservedItem() const;

	EPurchaseResult Purchase(const UShopItemDefinition& Item);

	FChannelModifiers GetModifiers(FName ChannelId) const;
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	//프로젝트 설정에 지정이 없으면 nullptr
	UPROPERTY(Transient)
	TObjectPtr<const UShopCatalog> Catalog;

	UPROPERTY(Transient)
	TObjectPtr<const UMissionCatalog> Missions;
#pragma endregion
};
