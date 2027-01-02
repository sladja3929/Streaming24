// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Weather/StreamWeather.h"
#include "LiveChatData.generated.h"

//같은 상황에서 나올 수 있는 채팅 문구 묶음
//클립 이벤트는 화면 속 움직임으로만 알리므로, 지금 화면에 무엇이 나타났다는 문구는 넣지 않음
USTRUCT(BlueprintType)
struct STREAMING24_API FChatLineSet
{
	GENERATED_BODY()

	//방송 사고 중에만 나오는 묶음. false면 정상 방송 중에만 나옴
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat")
	bool bAccident = false;

	//비우면 구간과 상관없이 나옴
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat")
	TArray<EDayPhase> Phases;

	//비우면 기후와 상관없이 나옴
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat")
	TArray<EStreamWeather> Weathers;

	//이 묶음의 문구가 뽑히는 비중
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat", meta = (ClampMin = "1"))
	int32 Weight = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat")
	TArray<FText> Lines;
};

//PC 방송 탭의 채팅. 속도는 1분에 RateScale × 시청자^RateExponent개. 시간은 모두 현실 시간
USTRUCT(BlueprintType)
struct STREAMING24_API FLiveChatTuning
{
	GENERATED_BODY()

	//10명 약 2개, 50명 약 6개, 200명 약 19개, 1000명 약 65개
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat", meta = (ClampMin = "0"))
	float RateScale = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat", meta = (ClampMin = "0", ClampMax = "1"))
	float RateExponent = 0.77f;

	//읽을 수 있는 속도의 상한
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat", meta = (ClampMin = "1"))
	float MaxPerMinute = 90.f;

	//채팅창에 남겨 두는 줄 수
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat", meta = (ClampMin = "1"))
	int32 MaxMessages = 40;

	//방송 중인 채널을 처음 볼 때 이만큼 전부터 오간 채팅을 채워 둠
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat", meta = (ClampMin = "0", Units = "s"))
	float BackfillSeconds = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat")
	TArray<FText> ViewerNames;

	//모든 채널에서 나오는 문구. 채널 고유의 문구는 채널 정의에 둠
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chat")
	TArray<FChatLineSet> CommonLines;
};
