// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ChannelDefinition.generated.h"

//채널 유형 하나의 정적 데이터. 게이지·배율·이벤트 등은 2·3단계에서 추가
UCLASS(BlueprintType)
class STREAMING24_API UChannelDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//저장 데이터와 연결하는 키. 출시 후 변경 금지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel")
	FName ChannelId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel")
	FText DisplayName;
#pragma endregion
};
