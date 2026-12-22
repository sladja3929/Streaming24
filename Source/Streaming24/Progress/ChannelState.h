// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ChannelState.generated.h"

UENUM(BlueprintType)
enum class EBroadcastState : uint8
{
	Offline UMETA(DisplayName = "오프라인"),
	Live UMETA(DisplayName = "방송 중"),
	Accident UMETA(DisplayName = "방송 사고")
};

//채널 하나의 진행 상태. 값의 계산은 2단계 방송 시뮬레이션이 담당
USTRUCT(BlueprintType)
struct FChannelState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FName ChannelId;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	EBroadcastState BroadcastState = EBroadcastState::Offline;

	//게이지별 남은 비율(0~1). 게이지가 없는 채널은 비어 있음
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	TArray<float> Gauges;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Viewers = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Subscribers = 0.0;

	//게임 1시간당 수익
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double RevenuePerHour = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double TotalRevenue = 0.0;
};
