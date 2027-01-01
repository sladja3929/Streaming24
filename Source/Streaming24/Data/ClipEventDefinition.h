// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Clock/DayPhase.h"
#include "Templates/SubclassOf.h"
#include "Weather/StreamWeather.h"
#include "ClipEventDefinition.generated.h"

class AActor;

UENUM(BlueprintType)
enum class EClipRarity : uint8
{
	Common UMETA(DisplayName = "일반"),
	Rare UMETA(DisplayName = "희귀")
};

//방송 화면에 잠깐 나타나는 이벤트 하나의 정의. 조건 배열이 비어 있으면 그 조건은 따지지 않음
USTRUCT(BlueprintType)
struct STREAMING24_API FClipEventDefinition
{
	GENERATED_BODY()

	//저장된 클립 수와 연결하는 키. 한 채널 안에서 겹치지 않아야 하며 출시 후 변경 금지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	FName EventId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	FText DisplayName;

	//클립으로 얻는 유입의 크기를 정함. 나올 확률은 Weight로 따로 지정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event")
	EClipRarity Rarity = EClipRarity::Common;

	//조건이 맞는 이벤트끼리 비교하는 상대 확률
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "0"))
	float Weight = 1.f;

	//화면에 머무는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Event", meta = (ClampMin = "1", Units = "Minutes"))
	int32 DurationMinutes = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	TArray<EDayPhase> Phases;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	TArray<EStreamWeather> Weathers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	TArray<EStreamSeason> Seasons;

	//하나라도 플레이어의 현재 선택이면 성립. 이름의 뜻은 채널 규칙(UChannelBehavior::HasChoice)이 해석
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
	TArray<FName> Choices;

	//이벤트 동안 나타나는 연출 액터
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSubclassOf<AActor> ActorClass;

	//스테이션 기준 등장 위치. 방송 카메라 화면 안에 들어오도록 지정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FTransform SpawnTransform;
};

//모든 채널이 함께 쓰는 클립 수치
USTRUCT(BlueprintType)
struct STREAMING24_API FClipTuning
{
	GENERATED_BODY()

	//한 채널에서 이벤트가 시작된 뒤 다음 이벤트가 시작될 때까지의 최소 간격
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (ClampMin = "0", Units = "Hours"))
	float MinGapHours = 4.f;

	//클립을 저장한 순간의 채널 유입에 곱해 더하는 비율
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (ClampMin = "0"))
	float CommonInflowRatio = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (ClampMin = "0"))
	float RareInflowRatio = 1.5f;

	//유입 보너스가 절반으로 줄어드는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (ClampMin = "0.1", Units = "Hours"))
	float InflowHalfLifeHours = 2.f;

	//클립을 저장할 때 오르는 신선도
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clip", meta = (ClampMin = "0", ClampMax = "1"))
	float FreshnessGain = 0.25f;

	float GetInflowRatio(EClipRarity Rarity) const { return Rarity == EClipRarity::Rare ? RareInflowRatio : CommonInflowRatio; }
};
