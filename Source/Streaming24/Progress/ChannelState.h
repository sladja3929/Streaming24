//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ChannelState.generated.h"

UENUM(BlueprintType, meta = (EnumDisplayNameFn = "ChannelState::GetBroadcastStateName"))
enum class EBroadcastState : uint8
{
	Offline UMETA(DisplayName = "오프라인"),
	Live UMETA(DisplayName = "방송 중"),
	Accident UMETA(DisplayName = "방송 사고")
};

namespace ChannelState
{
	//패키지 빌드용 이름. UMETA DisplayName은 에디터에만 있어 같은 이름을 유지
	STREAMING24_API FText GetBroadcastStateName(int32 Index);
}

//하루 동안의 기록. 자정에 끝난 날과 아직 지나는 중인 오늘에 함께 씀
USTRUCT(BlueprintType)
struct FChannelDayRecord
{
	GENERATED_BODY()

	//몇 일차인지. 오늘의 기록에서는 아직 0
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	int32 Day = 0;

	//하루가 끝난 0시의 구독자 수. 오늘의 기록에서는 아직 0
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Subscribers = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Revenue = 0.0;

	//매 분의 시청자 수를 더한 값
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double ViewerMinutes = 0.0;

	//채널이 열려 있던 시간 (게임 분). 방송을 끈 시간까지 포함
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	int32 Minutes = 0;

	//방송 사고가 나 있던 시간 (게임 분)
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	int32 AccidentMinutes = 0;

	double GetAverageViewers() const { return Minutes > 0 ? ViewerMinutes / Minutes : 0.0; }
};

//방송 화면에 나타나 있는 클립 이벤트. 계산은 ClipEvents가 담당
USTRUCT(BlueprintType)
struct FActiveClipEvent
{
	GENERATED_BODY()

	//없으면 None
	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	FName EventId;

	//끝나는 시각 (1일차 0시부터 누적한 게임 분)
	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	int32 EndMinutes = 0;

	//이번 이벤트를 클립으로 저장했는지 여부
	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	bool bSaved = false;

	bool IsActive() const { return !EventId.IsNone(); }
};

//판 한 장의 먼지. 면마다 따로 쌓임
USTRUCT(BlueprintType)
struct FRecordDust
{
	GENERATED_BODY()

	//0은 방금 닦은 상태, 1은 가장 더러운 상태
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	float Front = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	float Back = 0.f;

	float& Get(bool bBackSide) { return bBackSide ? Back : Front; }
	float Get(bool bBackSide) const { return bBackSide ? Back : Front; }
};

//받침대의 재킷 한 자리와 기계의 판 한 자리를 묶은 것
USTRUCT(BlueprintType)
struct FRecordSlot
{
	GENERATED_BODY()

	//받침대에 세운 재킷의 MaterialId
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FName JacketId;

	//기계에 넣은 판의 MaterialId. 재킷만 먼저 바꿔 세운 동안에는 JacketId와 다름
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FName DiscId;

	//넣어 둔 판의 뒷면이 위를 보는지 여부. 트는 중인 판은 FRecordDeckState::bBackSide를 씀
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	bool bBackSide = false;

	//다 틀어서 차례를 기다리지 않는 판
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	bool bPlayed = false;
};

//레코드판 채널에만 있는 상태. 규칙은 URecordBehavior가 담당
USTRUCT(BlueprintType)
struct FRecordDeckState
{
	GENERATED_BODY()

	//트는 순서대로의 자리. 쓸 수 있는 수는 FChannelModifiers::RecordSlots가 정하며, 아직 쓰지 않은 자리는 배열에 없을 수 있음
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	TArray<FRecordSlot> Slots;

	//지금 트는 자리. bEmpty이면 마지막으로 틀던 자리
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 PlaySlot = 0;

	//플래터가 비어 있음. 이때 LoadedMaterialId는 None이고 차례를 기다리는 판도 없음
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	bool bEmpty = false;

	//기계가 비어 있던 시간 (게임 분)
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 EmptyMinutes = 0;

	//올린 판의 뒷면이 위를 보는지 여부
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	bool bBackSide = false;

	//판을 올린 뒤 기계가 한 번 뒤집었는지 여부. 양면을 다 틀면 다음 판으로 넘어가거나 멈춤
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	bool bAutoFlipped = false;

	//기계가 스스로 면이나 판을 바꾸거나, 트는 중에 판을 갈아서 첫 곡이 더 늦게 시작하는 현실 시간(초)
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	float ExtraLeadSeconds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	bool bSkipping = false;

	//튀기 시작한 뒤 흐른 시간 (게임 분)
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 SkipMinutes = 0;

	//이 시각 전에는 튀지 않음 (1일차 0시부터 누적한 게임 분)
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 NextSkipMinutes = 0;

	//MaterialId별 먼지. 없으면 깨끗한 판
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	TMap<FName, FRecordDust> Dust;
};

//모닥불 채널의 불 상태. 남은 연료는 게이지에 있음. 기본값은 마른 채로 타는 불
USTRUCT(BlueprintType)
struct FCampfireState
{
	GENERATED_BODY()

	//꺼진 불. 연료를 채워도 따로 불을 붙여야 다시 탐
	UPROPERTY(BlueprintReadOnly, Category = "Campfire")
	bool bOut = false;

	//타는 동안 비에 젖은 정도(0~1). 1이 되면 꺼지며, 꺼져 있는 동안에는 0
	UPROPERTY(BlueprintReadOnly, Category = "Campfire")
	float Dampness = 0.f;
};

//플레이어가 고른 채널 아이콘. 고르지 않은 값은 None이고 UStreamUITheme가 채널의 기본 아이콘으로 채움
USTRUCT(BlueprintType)
struct FChannelIcon
{
	GENERATED_BODY()

	//UStreamUITheme::ChannelPictures의 이름
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FName Picture;

	//UStreamUITheme::ChannelIconColors의 이름
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FName Color;

	bool operator==(const FChannelIcon& Other) const = default;
};

//채널 하나의 장비와 방송 진행 상태. 시작 장비를 들이면 생기고 폐쇄해도 남음. 값의 계산은 BroadcastSimulation과 ClipEvents가 담당
USTRUCT(BlueprintType)
struct FChannelState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FName ChannelId;

	//플레이어가 지은 채널 이름. 비어 있으면 채널 정의의 기본 이름을 씀
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FString ChannelName;

	//플레이어가 지은 방송 이름. 비어 있으면 채널 정의의 기본 방송 제목을 씀
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FString BroadcastTitle;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FChannelIcon Icon;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	EBroadcastState BroadcastState = EBroadcastState::Offline;

	//장비만 들이고 아직 한 번도 개설하지 않은 채널인지 여부. 폐쇄한 채널은 false
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	bool bNeverOpened = false;

	//게이지별 남은 비율(0~1). 게이지가 없는 채널은 비어 있음
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	TArray<float> Gauges;

	//재료별 재고(MaterialId → 수량). 꺼내 들고 아직 쓰지 않은 재료도 포함
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	TMap<FName, int32> MaterialStock;

	//이 채널에서 해 본 행동의 횟수 (행동 이름 → 횟수). 상점 해금 조건으로 씀
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	TMap<FName, int32> ActionCounts;

	//지금 쓰고 있는 재료(레코드 채널에서 기계에 올린 판)의 MaterialId. 구분하지 않는 채널은 None
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FName LoadedMaterialId;

	//샀지만 PC에서 치워 둔 꾸미기의 ItemId. 여기에 없는 산 꾸미기는 모두 놓여 있음
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	TSet<FName> HiddenDecor;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Viewers = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Subscribers = 0.0;

	//최근 며칠의 기록. 오래된 것부터이며 ChannelTrend가 기록하고 읽음
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	TArray<FChannelDayRecord> PastDays;

	//오늘 0시부터 쌓는 기록
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	FChannelDayRecord Today;

	//채널의 신선도(0~1). 클립·업그레이드로 오르고 시간이 지나며 내려감. 플레이어에게는 숫자로 보이지 않는 값
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double Freshness = 1.0;

	//개설 직후 유입이 몰리는 기간이 끝나는 시각 (1일차 0시부터 누적한 게임 분). 0이면 그런 기간이 없음
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	int32 LaunchEndMinutes = 0;

	//그 기간의 세기. 처음 열면 1이고 다시 열면 더 약함
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double LaunchScale = 1.0;

	//게임 1시간당 수익
	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double RevenuePerHour = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Channel")
	double TotalRevenue = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	FActiveClipEvent ActiveClipEvent;

	//이 시각 전에는 다음 클립 이벤트가 시작되지 않음
	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	int32 NextClipEventMinutes = 0;

	//저장한 클립 수 (EventId → 횟수)
	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	TMap<FName, int32> ClipCounts;

	//클립이 늘린 유입. 시간이 지나며 0으로 줄어듦
	UPROPERTY(BlueprintReadOnly, Category = "Clip")
	double ClipInflow = 0.0;

	//레코드판 채널이 아니면 기본값
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FRecordDeckState Record;

	//모닥불 채널이 아니면 기본값
	UPROPERTY(BlueprintReadOnly, Category = "Campfire")
	FCampfireState Campfire;
};
