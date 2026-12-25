//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "RecordDefinition.generated.h"

class UMaterialInterface;
class UTexture2D;

//레코드판 한 장르. 한 번 사면 계속 씀. 판을 올리면 RefillAmount만큼의 재생 시간으로 새로 시작하고, 트는 동안 이 장르의 배율이 적용됨
UCLASS(BlueprintType)
class STREAMING24_API URecordDefinition : public UChannelMaterialDefinition
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//재킷 재질. 받침대, 책장, 손에 든 재킷에 함께 씀
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> JacketMaterial;

	//판 선택 화면에 보이는 재킷 그림. 재킷 재질과 같은 텍스처
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UTexture2D> JacketTexture;

	//판 가운데 라벨 재질
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> LabelMaterial;

	//잘 맞는 구간만 1보다 크게 둠. 채널 정의의 구간 배율과 곱함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FDayPhaseMultipliers PhaseMultipliers;

	//잘 맞는 기후만 1보다 크게 둠. 채널 정의의 기후 배율과 곱함
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FWeatherMultipliers WeatherMultipliers;
#pragma endregion

#pragma region "Public Functions"
	URecordDefinition()
	{
		UsePrompt = NSLOCTEXT("RecordDefinition", "Use", "{0} 올리기");
		ReusePrompt = NSLOCTEXT("RecordDefinition", "Reuse", "{0} 처음부터 다시 틀기");
		bReusable = true;
		InitialStock = 0;
	}

	//배율이 1보다 큰 구간과 기후의 이름. 없으면 빈 텍스트
	FText GetFitText() const;
#pragma endregion
};
