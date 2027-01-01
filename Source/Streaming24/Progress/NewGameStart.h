// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NewGameStart.generated.h"

//새 게임을 시작할 때 열려 있는 채널 하나의 상태. 적지 않은 값은 채널 정의의 처음 값
USTRUCT(BlueprintType)
struct FNewGameChannel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel")
	FName ChannelId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel")
	bool bBroadcasting = false;

	//게이지별 남은 비율(0~1). 모닥불은 0이면 꺼진 채로 시작
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel")
	TArray<float> Gauges;

	//재료별 재고 (MaterialId → 수량)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel")
	TMap<FName, int32> MaterialStock;

	//기계에 올려 둔 재료의 MaterialId. 구분하지 않는 채널은 비움
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel")
	FName LoadedMaterialId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel")
	TMap<FName, int32> ActionCounts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel", meta = (ClampMin = "0"))
	double Viewers = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel", meta = (ClampMin = "0"))
	double Subscribers = 0.0;

	//개설 직후 유입이 몰리는 기간의 남은 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Channel", meta = (ClampMin = "0", Units = "Hours"))
	float LaunchHoursLeft = 0.f;
};

//새 게임의 처음 상태
USTRUCT(BlueprintType)
struct FNewGameStart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ClampMin = "1"))
	int32 Day = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ClampMin = "0", ClampMax = "23"))
	int32 Hour = 8;

	//깨어난 뒤 지난 시간
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ClampMin = "0", Units = "Hours"))
	float AwakeHours = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	double Money = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	TArray<FNewGameChannel> Channels;

	//이미 산 것으로 볼 상점 항목 (ItemId → 횟수)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	TMap<FName, int32> Purchases;

	//채널과 관계없이 세는 행동
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	TMap<FName, int32> ActionCounts;
};
