// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BroadcastViewSubsystem.generated.h"

class AChannelStation;
class ASceneCapture2D;
class UBroadcastSimSubsystem;
class UGameClockSubsystem;
class UStreamProgressSubsystem;
class UTexture;
class UTextureRenderTarget2D;

//보고 있는 채널 하나의 캡처 액터와 화면
USTRUCT()
struct FBroadcastFeed
{
	GENERATED_BODY()

	FName ChannelId;

	UPROPERTY(Transient)
	TObjectPtr<ASceneCapture2D> Capture;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	//마지막으로 찍은 뒤 지난 시간
	float ElapsedSeconds = 0.f;

	//방송이 꺼진 채널은 false
	bool bHasPicture = false;

	//숨긴 컴포넌트 목록을 만들 때의 상태. 달라지면 목록을 다시 만듦
	bool bFullDetail = true;
	int32 AddedLevelCount = 0;
};

//방송 카메라가 찍는 화면을 채널마다 렌더 타깃에 담음. 보는 동안에만 캡처 액터와 렌더 타깃이 존재해 닫혀 있으면 비용이 없음
//보는 쪽(휴대 화면, PC 화면)은 한 번에 하나. 한 프레임에는 많아야 한 채널만 찍음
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

	//Viewer가 볼 채널 목록을 통째로 바꿈. 이미 보던 채널의 화면은 유지. 다른 Viewer가 보고 있었으면 넘겨받음
	void Watch(const UObject& InViewer, TConstArrayView<FName> ChannelIds);

	//Viewer가 보기를 끝냄. 이미 다른 Viewer가 넘겨받았으면 무시
	void Release(const UObject& InViewer);

	//더 자주 찍을 채널
	void SetFocusedChannel(FName ChannelId) { FocusedChannelId = ChannelId; }

	//방송 화면이 화면 전체를 덮는 동안 가려진 본 화면을 그리지 않음. Release하면 풀림
	void SetWorldViewCovered(const UObject& InViewer, bool bCovered);

	//아직 찍지 않았거나 방송이 꺼진 채널이면 nullptr
	UTexture* GetPicture(FName ChannelId) const;

	//개설된 순서
	TArray<FName> GetOpenedChannels() const;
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
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TArray<FBroadcastFeed> Feeds;

	TWeakObjectPtr<const UObject> Viewer;

	FName FocusedChannelId;

	bool bWatching = false;

	bool bWorldViewCovered = false;

	//지금까지 월드에 더해진 레벨 수
	int32 AddedLevelCount = 0;

	//본 화면이 느려졌는지 판단하는 프레임 시간의 이동 평균. 0이면 다음 프레임 값에서 시작
	float SmoothedFrameSeconds = 0.f;

	//직전 프레임에 방송 화면을 찍었는지 여부
	bool bCapturedLastFrame = false;

	//가려진 본 화면을 직전 프레임에 그렸는지 여부
	bool bCoveredWorldDrawn = false;

	//가려진 뒤 또는 환경광을 마지막으로 갱신한 뒤 지난 시간
	float WorldHiddenSeconds = 0.f;

	//환경광을 마지막으로 갱신하기 시작한 게임 시각(전체 분)
	double WorldRefreshedMinutes = 0.0;

	//환경광을 갱신하려고 본 화면을 그릴 남은 프레임 수
	int32 WorldRefreshFrames = 0;
#pragma endregion

#pragma region "Private Functions"
	//개설된 채널의 스테이션. 없으면 nullptr
	AChannelStation* FindOpenedStation(FName ChannelId) const;

	void HandleLevelAdded(ULevel* Level, UWorld* World);

	bool CreateFeed(FName ChannelId, FBroadcastFeed& OutFeed);

	void CaptureFeed(const AChannelStation& Station, FBroadcastFeed& Feed) const;

	//이 캡처에서만 안 보이게 할 컴포넌트. 카메라 자신은 항상, bFullDetail이 false면 배경 식생 일부까지
	void UpdateHiddenComponents(const AChannelStation& Station, USceneCaptureComponent2D& Component, bool bFullDetail) const;

	//이번 프레임에 본 화면을 그리면 true 반환. bCaptureWaiting이면 캡처할 프레임을 남겨 둠
	bool UpdateCoveredWorldView(float DeltaTime, bool bCaptureWaiting);

	void SetWorldRendering(bool bEnabled) const;

	void StopWatching();

	static void DestroyCaptures(TConstArrayView<FBroadcastFeed> OldFeeds);
#pragma endregion
};
