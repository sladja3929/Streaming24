// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ShopCatalog.generated.h"

class UShopItemDefinition;

//상점에서 파는 전체 항목. 목록 순서대로 표시
UCLASS(BlueprintType)
class STREAMING24_API UShopCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop")
	TArray<TObjectPtr<UShopItemDefinition>> Items;
#pragma endregion

#pragma region "Public Functions"
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
