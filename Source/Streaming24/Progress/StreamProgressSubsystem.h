// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Progress/ChannelState.h"
#include "Subsystems/WorldSubsystem.h"
#include "StreamProgressSubsystem.generated.h"

class UChannelDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMoneyChanged, double, NewMoney);
DECLARE_MULTICAST_DELEGATE(FOnProgressLoaded);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnChannelOpened, FName);
DECLARE_MULTICAST_DELEGATE(FOnGoalReached);

//저장 대상이 되는 진행 상태(돈, 채널별 상태, 구매 기록)의 원본이자 저장·로드 진입점
UCLASS()
class STREAMING24_API UStreamProgressSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(BlueprintAssignable, Category = "Progress")
	FOnMoneyChanged OnMoneyChanged;

	//로드로 상태 전체가 교체된 뒤 발행
	FOnProgressLoaded OnProgressLoaded;

	FOnChannelOpened OnChannelOpened;

	//목표 수익에 처음 도달했을 때 한 번 발행
	FOnGoalReached OnGoalReached;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Progress")
	double GetMoney() const { return Money; }

	//지출은 음수. 잔액은 0 아래로 내려가지 않음
	void AddMoney(double Amount);

	//개설한 채널만 들어 있음
	const TArray<FChannelState>& GetChannels() const { return Channels; }

	//개설하지 않은 채널이면 nullptr. 포인터는 다음 채널 개설이나 로드 전까지만 유효
	const FChannelState* FindChannel(FName ChannelId) const;
	FChannelState* FindChannel(FName ChannelId);

	//이미 개설했거나 ChannelId가 없으면 false 반환
	bool OpenChannel(const UChannelDefinition& Definition);

	//상점 항목별 구매 횟수
	int32 GetPurchaseCount(FName ItemId) const { return Purchases.FindRef(ItemId); }

	void AddPurchase(FName ItemId);

	//모든 채널의 누적 수익
	double GetTotalRevenue() const;

	//기후 일정을 정하는 시드. 새 게임마다 무작위
	int32 GetWeatherSeed() const { return WeatherSeed; }

	//마지막으로 깨어난 시각 (1일차 0시부터 누적한 게임 분)
	int32 GetWakeMinutes() const { return WakeMinutes; }

	void SetWakeMinutes(int32 InWakeMinutes) { WakeMinutes = InWakeMinutes; }

	bool IsGoalReached() const { return bGoalReached; }

	//누적 수익이 목표에 닿았으면 달성으로 기록
	void UpdateGoal(double TargetRevenue);

	UFUNCTION(BlueprintCallable, Category = "Progress")
	bool SaveProgress() const;

	//저장 파일이 있는지 여부. 버전이 달라 읽지 못할 수도 있음
	bool HasSavedProgress() const;

	//저장이 없거나 읽을 수 없으면 현재 상태를 그대로 두고 false 반환
	UFUNCTION(BlueprintCallable, Category = "Progress")
	bool LoadProgress();
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	double Money = 0.0;

	TArray<FChannelState> Channels;

	TMap<FName, int32> Purchases;

	bool bGoalReached = false;

	int32 WeatherSeed = 0;

	int32 WakeMinutes = 0;
#pragma endregion
};
