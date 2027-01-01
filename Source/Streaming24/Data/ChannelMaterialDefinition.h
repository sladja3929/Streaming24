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

	//쓰는 곳을 볼 때의 상호작용 문구. 지금 쓸 수 없으면 회색으로 나옴. 든 물건의 이름은 화면 아래에 따로 나오므로 넣지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Refill")
	FText UsePrompt = NSLOCTEXT("MaterialRefill", "Refill", "넣기");

	//지금은 쓸 수 없을 때 화면 가운데에 나오는 이유
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Refill")
	FText BlockReason = NSLOCTEXT("MaterialRefill", "NotNeeded", "가득 찼습니다");

	//써도 없어지지 않는 재료. 재고는 가졌으면 1, 아니면 0이고 마지막에 쓴 것은 채널에 놓여 있음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stock")
	bool bReusable = false;

	//채널을 처음 열었을 때 들어 있는 수량
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stock", meta = (ClampMin = "0"))
	int32 InitialStock = 3;

	//보관할 수 있는 최대 수량. 0이면 제한 없음. 이미 넘는 저장은 줄이지 않고 새로 넣지만 못하게 함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stock", meta = (ClampMin = "0"))
	int32 MaxStock = 0;
#pragma endregion

#pragma region "Public Functions"
	//재고가 Stock일 때 Count개를 더 넣을 수 있는지 여부
	bool HasRoom(int32 Stock, int32 Count) const { return MaxStock <= 0 || Stock + Count <= MaxStock; }

	//보관함에서 꺼내는 행동의 이름 (StreamAction). 임무가 강조할 조작을 고를 때 사용
	virtual FName GetTakeOutAction() const;

	//화면에 수량을 적는 공통 양식. 최대 수량이 있으면 "3/12개", 없으면 "3개"
	FText GetStockText(int32 Stock) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
