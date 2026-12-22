// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Progress/ChannelState.h"
#include "StreamSaveGame.generated.h"

UCLASS()
class STREAMING24_API UStreamSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//저장 구조의 의미가 바뀔 때 올림. 필드 추가만으로는 올리지 않음
	static constexpr int32 CurrentVersion = 1;

	//0이면 버전이 기록되지 않은 데이터
	UPROPERTY()
	int32 Version = 0;

	UPROPERTY()
	int32 TotalMinutes = 0;

	UPROPERTY()
	double Money = 0.0;

	UPROPERTY()
	TArray<FChannelState> Channels;
#pragma endregion
};
