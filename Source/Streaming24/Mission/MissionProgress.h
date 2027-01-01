// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "MissionProgress.generated.h"

//띄워 둔 묶음의 한 줄
USTRUCT(BlueprintType)
struct FMissionLineProgress
{
	GENERATED_BODY()

	//한 번 끝난 줄은 조건이 다시 풀려도 끝난 채로 둠
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bDone = false;

	//묶음이 뜬 순간의 횟수. 뜬 뒤에 한 것만 세는 줄에서 씀
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	int32 StartCount = 0;
};

//임무 진행. 규칙은 MissionRules가 담당
USTRUCT(BlueprintType)
struct FMissionProgress
{
	GENERATED_BODY()

	//튜토리얼 진행 중. 이동안 날씨와 사건은 임무가 정한 대로만 일어나고 살 수 있는 물건이 정해져 있음
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	bool bTutorial = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	TSet<FName> CompletedGroups;

	//띄워 둔 묶음. 없으면 None
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName ActiveGroup;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	TArray<FMissionLineProgress> Lines;

	//튜토리얼의 클립 이벤트를 일으킬 시각 (누적 게임 분). 정해지지 않았으면 INDEX_NONE
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	int32 NextClipMinutes = INDEX_NONE;

	//튜토리얼의 비가 그치는 시각 (누적 게임 분). 정해지지 않았으면 INDEX_NONE
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	int32 RainEndMinutes = INDEX_NONE;
};
