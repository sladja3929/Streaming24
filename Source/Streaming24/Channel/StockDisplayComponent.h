//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "StockDisplayComponent.generated.h"

class UChannelMaterialDefinition;

//보관함에 남은 재료를 그 수만큼 그림. 콜리전이 없고 조작은 보관함(UMaterialStorageComponent)이 담당
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UStockDisplayComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UStockDisplayComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	const UChannelMaterialDefinition* GetMaterialDefinition() const { return Material; }

	//다음에 들어올 재료 중 Offset번째(0부터)가 놓일 월드 자리. -1이면 마지막으로 놓인 재료의 자리
	FTransform GetNextSlotTransform(int32 Offset) const;
#pragma endregion

protected:
#pragma region "Protected Variables"
	//스테이션 채널 정의의 Materials에 있는 재료여야 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stock")
	TObjectPtr<UChannelMaterialDefinition> Material;

	//채워지는 순서대로 놓이는 자리. 재고가 자리보다 많으면 자리 수만큼만 보임
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stock")
	TArray<FTransform> Slots;
#pragma endregion
};
