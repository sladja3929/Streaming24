// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "StreamSettings.generated.h"

class UStreamTuningData;

//프로젝트 설정 > 게임 > Streaming24. 전역 데이터 에셋 지정
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Streaming24"))
class STREAMING24_API UStreamSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UStreamTuningData> TuningData;
#pragma endregion

#pragma region "Public Functions"
	virtual FName GetCategoryName() const override { return TEXT("Game"); }
#pragma endregion
};
