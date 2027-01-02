// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Broadcast/LiveChat.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LiveChatSubsystem.generated.h"

class UBroadcastSimSubsystem;
class UGameClockSubsystem;
class UStreamProgressSubsystem;
class UWeatherSubsystem;

//채널별 채팅을 보관. 보고 있는 채널만 계산하고, 안 보던 동안의 채팅은 다시 볼 때 한 번에 채움
UCLASS()
class STREAMING24_API ULiveChatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	//지금까지 흐른 시간만큼 채팅을 진행하고 돌려줌. 방송이 꺼져 있으면 비어 있음
	//돌려준 값은 다음 호출 전까지만 사용
	const FChatFeed& Update(FName ChannelId);
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	struct FChannelChat
	{
		FChatFeed Feed;

		//마지막으로 진행한 월드 시각(초). 음수면 처음 봄
		double UpdatedSeconds = -1.0;
	};

	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UWeatherSubsystem> Weather;

	TMap<FName, FChannelChat> Chats;

	FRandomStream Random;
#pragma endregion

#pragma region "Private Functions"
	void ResetChat(FName ChannelId);
	void HandleChannelClosed(FName ChannelId);
	void HandleProgressLoaded();
#pragma endregion
};
