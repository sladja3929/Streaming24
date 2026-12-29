//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/ChannelMaterialDefinition.h"
#include "FirewoodDefinition.generated.h"

class UMaterialInterface;

//모닥불 장작 한 수종. 오래 타는 정도는 RefillAmount, 여기에는 화면에 보이는 차이만 둠
UCLASS(BlueprintType)
class STREAMING24_API UFirewoodDefinition : public UChannelMaterialDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//불 속 장작에 입히는 수종별 재질. 비우면 메시의 기본 재질
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Firewood")
	TObjectPtr<UMaterialInterface> LogMaterial;

	//연기 양 배율. 송진이 많은 나무일수록 큼
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firewood", meta = (ClampMin = "0"))
	float SmokeScale = 1.f;

	//불똥과 탁탁 튀는 소리의 배율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firewood", meta = (ClampMin = "0"))
	float SparkScale = 1.f;
#pragma endregion

#pragma region "Public Functions"
	UFirewoodDefinition()
	{
		UsePrompt = NSLOCTEXT("FirewoodDefinition", "Use", "장작 넣기");
		BlockReason = NSLOCTEXT("FirewoodDefinition", "Blocked", "장작이 가득 찼습니다");
	}
#pragma endregion
};
