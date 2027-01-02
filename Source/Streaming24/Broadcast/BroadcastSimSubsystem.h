// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Clock/GameClockSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "BroadcastSimSubsystem.generated.h"

class AChannelStation;
enum class EClipResult : uint8;
class UChannelDefinition;
class UShopSubsystem;
class UStreamProgressSubsystem;
class UWeatherSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBroadcastStarted, FName /*ChannelId*/);

//등록된 스테이션 전체를 시계 스텝마다 한 번씩 계산하고 수익을 모아 매일 0시에 정산
UCLASS()
class STREAMING24_API UBroadcastSimSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//1분 스텝마다 모든 채널의 계산이 끝난 뒤 발행. 계산 결과를 집계하는 쪽은 시계 대신 이 신호를 사용
	FOnMinuteStep OnMinuteSimulated;

	//꺼져 있던 방송을 켠 순간. 카메라·PC·디버그 패널이 모두 같은 경로로 알림
	FOnBroadcastStarted OnBroadcastStarted;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	//채널 정의가 없거나 같은 채널이 이미 있으면 false 반환
	bool RegisterStation(AChannelStation* Station);

	void UnregisterStation(AChannelStation* Station);

	//없으면 nullptr
	AChannelStation* FindStation(FName ChannelId) const;

	TConstArrayView<TObjectPtr<AChannelStation>> GetStations() const { return Stations; }

	//현재 시각·기후·업그레이드를 담은 계산 조건. Definition보다 오래 보관 금지
	FChannelContext MakeContext(const UChannelDefinition& Definition) const;

	//잠든 시각을 채널 규칙에 알림. 깨어나면 INDEX_NONE
	void SetSleepStart(int32 TotalMinutes) { SleepStartMinutes = TotalMinutes; }

	bool IsAsleep() const { return SleepStartMinutes != INDEX_NONE; }

	//등록된 채널의 현재 목표 시청자
	TOptional<FViewerTarget> GetViewerTarget(FName ChannelId) const;

	//진행 중인 이벤트를 클립으로 저장. 개설하지 않은 채널은 NoEvent
	EClipResult SaveClip(FName ChannelId);

	//조건과 확률을 무시하고 이벤트 시작. EventId가 None이면 첫 이벤트. 디버그용
	bool ForceClipEvent(FName ChannelId, FName EventId);
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TObjectPtr<UWeatherSubsystem> Weather;

	UPROPERTY(Transient)
	TObjectPtr<UShopSubsystem> Shop;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AChannelStation>> Stations;

	int32 SleepStartMinutes = INDEX_NONE;
#pragma endregion

#pragma region "Private Functions"
	void HandleMinuteStep(int32 TotalMinutes);

	//데이터로 지정한 액터가 생성되므로 채널 상태 계산이 모두 끝난 뒤에 호출
	void RefreshClipEvents();

	void HandleProgressLoaded();
	void HandleEquipmentAdded(FName ChannelId);
	void HandleChannelClosed(FName ChannelId);

	//처음부터 있는 채널을 열고, 시작 장비를 산 기록만 있으면 장비를 들임. 이미 있으면 아무것도 하지 않음
	void EnsureEquipment(const UChannelDefinition& Definition);

	//들고 있던 재료와 연출을 정리하고 지금 상태에서 다시 시작
	static void ResetStation(AChannelStation& Station);
#pragma endregion
};
