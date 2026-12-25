// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ChannelMaterialDefinition.generated.h"

class AChannelMaterialItem;

//채널 게이지를 채우는 재료 하나의 정적 데이터
UCLASS(BlueprintType)
class STREAMING24_API UChannelMaterialDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//재고를 저장하는 키. 출시 후 변경 금지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Material")
	FName MaterialId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Material")
	FText DisplayName;

	//보관함에서 꺼냈을 때 손에 드는 물체
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Material")
	TSubclassOf<AChannelMaterialItem> ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refill", meta = (ClampMin = "0"))
	int32 GaugeIndex = 0;

	//1개를 썼을 때 채워지는 게이지 비율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refill", meta = (ClampMin = "0", ClampMax = "1"))
	float RefillAmount = 0.35f;

	//보충할 때 누르고 있어야 하는 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Refill", meta = (ClampMin = "0", Units = "s"))
	float RefillHoldTime = 0.8f;

	//쓸 수 있을 때의 상호작용 문구. {0}은 DisplayName
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Refill")
	FText UsePrompt = NSLOCTEXT("MaterialRefill", "Refill", "{0} 보충");

	//지금은 쓸 수 없을 때의 상호작용 문구. {0}은 DisplayName
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Refill")
	FText BlockedPrompt = NSLOCTEXT("MaterialRefill", "NotNeeded", "아직 {0} 보충이 필요 없음");

	//빈손으로 채널에 있는 재료를 다시 쓸 때의 상호작용 문구. bReusable일 때만 쓰고 {0}은 DisplayName
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Refill")
	FText ReusePrompt = NSLOCTEXT("MaterialRefill", "Reuse", "{0} 다시 쓰기");

	//써도 없어지지 않는 재료. 재고는 가졌으면 1, 아니면 0이고 마지막에 쓴 것은 채널에 놓여 있음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stock")
	bool bReusable = false;

	//채널을 처음 열었을 때 들어 있는 수량
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stock", meta = (ClampMin = "0"))
	int32 InitialStock = 3;
#pragma endregion

#pragma region "Public Functions"
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
