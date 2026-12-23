// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BroadcastViewSubsystem.generated.h"

class AChannelStation;
class ASceneCapture2D;
class UBroadcastSimSubsystem;
class UStreamProgressSubsystem;
class UTextureRenderTarget2D;

//방송 카메라가 찍는 화면을 렌더 타깃 하나에 담음. 보는 동안에만 캡처 액터와 렌더 타깃이 존재해 닫혀 있으면 비용이 없음
UCLASS()
class STREAMING24_API UBroadcastViewSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	//마지막으로 보던 채널부터 보기 시작. 볼 수 없으면 가장 먼저 개설한 채널
	void Open();

	void Close();

	bool IsOpen() const { return Capture != nullptr; }

	//개설하지 않은 채널은 무시
	void ViewChannel(FName ChannelId);

	//보는 채널이 없거나 사라졌으면 가장 먼저 개설한 채널로 바꿈
	void EnsureViewedChannel();

	//닫혀 있거나 볼 채널이 없으면 nullptr
	AChannelStation* GetViewedStation() const;

	//닫혀 있으면 nullptr
	UTextureRenderTarget2D* GetRenderTarget() const { return RenderTarget; }

	//지금 보는 채널의 화면이 렌더 타깃에 담겨 있는지 여부. 방송이 꺼진 채널은 false
	bool HasPicture() const { return bHasPicture; }
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TObjectPtr<ASceneCapture2D> Capture;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	//닫아도 유지해 다음에 열 때 이어서 봄
	FName ViewedChannelId;

	//마지막으로 찍은 뒤 지난 시간
	float ElapsedSeconds = 0.f;

	bool bHasPicture = false;
#pragma endregion

#pragma region "Private Functions"
	//개설된 채널의 스테이션. 없으면 nullptr
	AChannelStation* FindOpenedStation(FName ChannelId) const;

	void CaptureStation(const AChannelStation& Station);
#pragma endregion
};
