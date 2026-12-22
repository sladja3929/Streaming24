// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Progress/ChannelState.h"
#include "Subsystems/WorldSubsystem.h"
#include "StreamProgressSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMoneyChanged, double, NewMoney);
DECLARE_MULTICAST_DELEGATE(FOnProgressLoaded);

//저장 대상이 되는 진행 상태(돈, 채널별 상태)의 원본이자 저장·로드 진입점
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
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Progress")
	double GetMoney() const { return Money; }

	//지출은 음수. 잔액은 0 아래로 내려가지 않음
	void AddMoney(double Amount);

	const TArray<FChannelState>& GetChannels() const { return Channels; }

	//참조는 다음 채널 추가나 로드 전까지만 유효
	FChannelState& FindOrAddChannel(FName ChannelId);

	UFUNCTION(BlueprintCallable, Category = "Progress")
	bool SaveProgress() const;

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
#pragma endregion
};
