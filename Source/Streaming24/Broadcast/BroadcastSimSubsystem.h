// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Channel/ChannelBehavior.h"
#include "Subsystems/WorldSubsystem.h"
#include "BroadcastSimSubsystem.generated.h"

class AChannelStation;
class UChannelDefinition;
class UGameClockSubsystem;
class UShopSubsystem;
class UStreamProgressSubsystem;
class UWeatherSubsystem;

//등록된 스테이션 전체를 시계 스텝마다 한 번씩 계산하고 수익을 계정에 더함
UCLASS()
class STREAMING24_API UBroadcastSimSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	//채널 정의가 없거나 같은 채널이 이미 있으면 false 반환
	bool RegisterStation(AChannelStation* Station);

	void UnregisterStation(AChannelStation* Station);

	//없으면 nullptr
	AChannelStation* FindStation(FName ChannelId) const;

	//현재 시각·기후·업그레이드를 담은 계산 조건. Definition보다 오래 보관 금지
	FChannelContext MakeContext(const UChannelDefinition& Definition) const;

	//등록된 채널의 현재 목표 시청자
	TOptional<FViewerTarget> GetViewerTarget(FName ChannelId) const;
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
#pragma endregion

#pragma region "Private Functions"
	void HandleMinuteStep(int32 TotalMinutes);
	void HandleProgressLoaded();
	void HandleChannelOpened(FName ChannelId);
#pragma endregion
};
