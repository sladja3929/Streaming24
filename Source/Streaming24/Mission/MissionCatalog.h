// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Progress/NewGameStart.h"
#include "MissionCatalog.generated.h"

UENUM(BlueprintType)
enum class EMissionConditionType : uint8
{
	//Name 행동을 Count번 함. ChannelId를 비우면 채널과 관계없이 세는 행동
	Action,
	ChannelOpened,
	Broadcasting,
	//메인이 켜져 있음 (타는 불, 도는 판)
	MainOn,
	MainOff,
	//가장 적은 게이지가 Value 이상
	Gauge,
	//시청자가 Count명 이상
	Viewers,
	//그 채널에서 저장한 클립이 Count개 이상
	ClipSaved,
	//Name 상점 항목을 Count번 삼
	Purchased,
	Raining,
	NotRaining,
	//게임을 시작한 날부터 센 시각이 Value시 이상. 1일차 17시는 17
	TimeReached,
	//튜토리얼의 비가 내렸다가 그침
	ScriptedRainEnded,
	//채널 고유 상태 Name의 값이 Count 이상 (UChannelBehavior::GetStatusCount)
	Status
};

//임무 조건 하나. 종류마다 쓰는 값만 채움
USTRUCT(BlueprintType)
struct FMissionCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	EMissionConditionType Type = EMissionConditionType::Action;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName ChannelId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission", meta = (ClampMin = "1"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Value = 0.f;
};

USTRUCT(BlueprintType)
struct FMissionLineDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FMissionCondition Condition;

	//묶음이 뜬 뒤에 한 것만 셈
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bSinceShown = false;

	//줄이 남아 있는 동안 강조할 상호작용 (StreamAction의 이름). OpenHandheld는 휴대 화면을 여는 Tab을 강조
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hint")
	TArray<FName> HintActions;

	//줄이 남아 있는 동안 그 채널의 물건을 들면 강조할 키 (FGetMissionKeys의 이름)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hint")
	TArray<FName> HeldKeys;

	//줄이 남아 있는 동안 휴대 화면을 연 뒤부터 일으킬 클립 이벤트. 놓치면 되풀이
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Script")
	FName ClipEventId;

	//줄이 끝나면 튜토리얼의 비를 예약
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Script")
	bool bSchedulesRain = false;
};

//한 번에 띄우는 임무 묶음
USTRUCT(BlueprintType)
struct FMissionGroupDefinition
{
	GENERATED_BODY()

	//저장에 남으므로 출시 후 변경 금지
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName GroupId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FText Title;

	//모두 맞으면 뜸. 둘 다 비어 있으면 차례가 오자마자 뜸
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FMissionCondition> StartConditions;

	//StartConditions와 관계없이 하나만 맞아도 뜸
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FMissionCondition> AlternativeStarts;

	//화면에 네 줄까지만 들어감
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission", meta = (TitleProperty = "Label"))
	TArray<FMissionLineDefinition> Lines;
};

//임무 전체와 새 게임의 처음 상태
UCLASS(BlueprintType)
class STREAMING24_API UMissionCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//차례대로 뜨는 묶음. 마지막 묶음이 끝나면 튜토리얼도 끝남
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission", meta = (TitleProperty = "GroupId"))
	TArray<FMissionGroupDefinition> TutorialGroups;

	//튜토리얼이 끝난 뒤 조건이 처음 맞을 때 한 번만 뜨는 묶음. 여럿이 맞으면 앞의 것부터
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission", meta = (TitleProperty = "GroupId"))
	TArray<FMissionGroupDefinition> OnceGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	FNewGameStart TutorialStart;

	//튜토리얼을 건너뛴 처음 상태
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	FNewGameStart SkippedStart;

	//튜토리얼 동안 살 수 있는 상점 항목 (ItemId). 돈을 다 써서 막히는 것을 막음
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
	TArray<FName> TutorialItems;

	//튜토리얼 동안 이 항목을 사기 전에는 다른 것을 사서 잔액이 이 가격 아래로 내려가지 않게 함
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
	FName ReservedItem;

	//휴대 화면을 연 뒤 첫 클립 이벤트까지
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial", meta = (ClampMin = "0", Units = "min"))
	int32 ClipDelayMinutes = 15;

	//놓친 이벤트가 끝난 뒤 다시 나올 때까지
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial", meta = (ClampMin = "1", Units = "min"))
	int32 ClipRepeatMinutes = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial", meta = (ClampMin = "0", Units = "min"))
	int32 RainDelayMinutes = 90;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial", meta = (ClampMin = "1", Units = "min"))
	int32 RainMinutes = 180;

	//이 채널을 이미 열었으면 비가 필요 없으므로 예약하지 않음
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
	FName RainPurposeChannel;
#pragma endregion

#pragma region "Public Functions"
	//프로젝트 설정에 지정이 없으면 nullptr
	static const UMissionCatalog* Get();

	//없으면 nullptr
	const FMissionGroupDefinition* FindGroup(FName GroupId) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion
};
