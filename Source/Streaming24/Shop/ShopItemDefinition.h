// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/ChannelModifiers.h"
#include "Engine/DataAsset.h"
#include "ShopItemDefinition.generated.h"

class UChannelDefinition;
class UChannelMaterialDefinition;
class UStreamProgressSubsystem;
class UTexture2D;

//PC에서 파는 항목 하나. 산 뒤의 효과는 종류별 하위 클래스가 처리
UCLASS(Abstract, BlueprintType)
class STREAMING24_API UShopItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//구매 기록을 저장하는 키. 출시 후 변경 금지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FName ItemId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop", meta = (MultiLine = true))
	FText Description;

	//상점 카드의 상품 사진. 가로세로 660x400 비율에 밝은 바탕. 없으면 사진 자리를 비워 둠
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TSoftObjectPtr<UTexture2D> Photo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0"))
	double Price = 10.0;

	//살 수 있는 횟수. 0이면 제한 없음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0"))
	int32 MaxPurchases = 0;

	//효과를 적용할 채널
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UChannelDefinition> Channel;

	//먼저 사야 하는 앞 단계 항목. 없으면 바로 살 수 있음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop")
	TObjectPtr<UShopItemDefinition> RequiredItem;

	//먼저 해야 하는 행동(FChannelState::ActionCounts의 키). 비우면 조건 없음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop|Unlock")
	FName RequiredAction;

	//목록에 표시할 행동 이름
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shop|Unlock")
	FText RequiredActionName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop|Unlock", meta = (ClampMin = "1"))
	int32 RequiredActionCount = 1;
#pragma endregion

#pragma region "Public Functions"
	//더 살 수 없는 상태인지 여부. 기본은 구매 횟수가 MaxPurchases에 도달한 상태
	virtual bool IsSoldOut(const UStreamProgressSubsystem& Progress) const;

	//항목이 효과를 낼 수 있는 상태인지 여부. 기본은 채널의 장비를 가진 상태
	virtual bool IsUsable(const UStreamProgressSubsystem& Progress) const;

	//구매 직후 한 번 적용하는 효과
	virtual void Apply(UStreamProgressSubsystem& Progress) const {}

	//보유하는 동안 채널에 계속 적용하는 보정. 없으면 nullptr
	virtual const FChannelModifiers* GetModifiers() const { return nullptr; }

	//앞 단계가 없거나 이미 산 상태인지 여부
	bool HasRequiredItem(const UStreamProgressSubsystem& Progress) const;

	//Channel에서 RequiredAction을 한 횟수
	int32 GetActionCount(const UStreamProgressSubsystem& Progress) const;

	//먼저 해야 하는 행동이 없거나 이미 채운 상태인지 여부
	bool HasRequiredAction(const UStreamProgressSubsystem& Progress) const;

	//산 것을 넣을 자리가 있는지 여부. 기본은 자리를 쓰지 않음
	virtual bool HasStorageRoom(const UStreamProgressSubsystem& Progress) const { return true; }

	//목록에 표시할 현재 보유 상태. 표시할 것이 없으면 빈 텍스트
	virtual FText GetOwnedText(const UStreamProgressSubsystem& Progress) const;

	//GetOwnedText가 플레이어가 이어서 할 일이면 true. 목록에서 강조해 표시
	virtual bool IsOwnedTextNextStep(const UStreamProgressSubsystem& Progress) const { return false; }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};

//채널 보관함에 재료를 채우는 항목. 써도 없어지지 않는 재료(bReusable)는 한 번만 살 수 있음
UCLASS()
class STREAMING24_API UMaterialShopItem : public UShopItemDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//Channel의 Materials에 있는 재료여야 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Material")
	TObjectPtr<UChannelMaterialDefinition> Material;

	//bReusable 재료는 수량과 관계없이 하나만 가짐
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material", meta = (ClampMin = "1"))
	int32 Quantity = 5;
#pragma endregion

#pragma region "Public Functions"
	virtual bool IsSoldOut(const UStreamProgressSubsystem& Progress) const override;
	virtual bool IsUsable(const UStreamProgressSubsystem& Progress) const override;
	virtual bool HasStorageRoom(const UStreamProgressSubsystem& Progress) const override;
	virtual void Apply(UStreamProgressSubsystem& Progress) const override;
	virtual FText GetOwnedText(const UStreamProgressSubsystem& Progress) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};

//채널의 시작 장비. 사면 바로 집에서 쓸 수 있고, 방송하려면 방송 화면에서 따로 무료로 개설
UCLASS()
class STREAMING24_API UChannelShopItem : public UShopItemDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UChannelShopItem();

	//구매 기록 없이 들인 장비(디버그 개설 등)도 가진 것으로 봄
	virtual bool IsSoldOut(const UStreamProgressSubsystem& Progress) const override;
	virtual bool IsUsable(const UStreamProgressSubsystem& Progress) const override;
	virtual void Apply(UStreamProgressSubsystem& Progress) const override;
	virtual FText GetOwnedText(const UStreamProgressSubsystem& Progress) const override;
	virtual bool IsOwnedTextNextStep(const UStreamProgressSubsystem& Progress) const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};

//업그레이드. 꾸미기는 UDecorShopItem. 여러 번 살 수 있으면 산 횟수만큼 보정이 겹침
UCLASS()
class STREAMING24_API UModifierShopItem : public UShopItemDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modifier")
	FChannelModifiers Modifiers;
#pragma endregion

#pragma region "Public Functions"
	UModifierShopItem();

	//보정은 구매 횟수로 계산하므로 채널의 신선도만 올림
	virtual void Apply(UStreamProgressSubsystem& Progress) const override;

	virtual const FChannelModifiers* GetModifiers() const override { return &Modifiers; }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
