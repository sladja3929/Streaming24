// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "SceneTypes.h"
#include "StreamLocalPlayer.generated.h"

class UPrimitiveComponent;

//본 화면 렌더러가 플레이어 시점 대신 그릴 방송 카메라
struct STREAMING24_API FBroadcastWorldView
{
	FVector Location = FVector::ZeroVector;

	FRotator Rotation = FRotator::ZeroRotator;

	//가로 기준
	float FieldOfView = 60.f;

	//영상을 그릴 영역. 게임 뷰포트의 픽셀 기준
	FIntRect PixelRect;

	//본 화면 렌더 배율에 곱하는 값. 작은 영역만 그리는 만큼 높여 같은 비용으로 더 선명하게 그림
	float ResolutionScale = 1.f;

	//찍는 쪽 액터. 이 액터의 Owner No See 메시는 빠짐
	TWeakObjectPtr<const AActor> ViewActor;

	//이 시점에서만 안 보이게 할 컴포넌트
	TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenComponents;
};

//방송 카메라의 시점을 본 화면과 같은 렌더러로 화면 일부에 그릴 수 있는 로컬 플레이어
//플레이어 카메라는 건드리지 않고 그리는 순간에만 시점과 영역을 바꿈. Config/DefaultEngine.ini의 LocalPlayerClassName에 지정
UCLASS()
class STREAMING24_API UStreamLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//매 프레임 불러도 됨. ViewActor가 바뀌면 이전 프레임의 잔상과 노출을 이어받지 않음
	void SetBroadcastView(const FBroadcastWorldView& InView);

	//플레이어 시점으로 되돌림
	void ClearBroadcastView();

	bool HasBroadcastView() const { return BroadcastView.IsSet(); }

	//지금 카메라의 화면이 한 번이라도 그려졌는지 여부. 그 전에 UI의 배경을 걷으면 플레이어 시점이 한 프레임 비침
	bool IsBroadcastViewDrawn() const { return BroadcastView.IsSet() && bBroadcastViewDrawn; }

	virtual FSceneView* CalcSceneView(FSceneViewFamily* ViewFamily, FVector& OutViewLocation, FRotator& OutViewRotation, FViewport* Viewport, FViewElementDrawer* ViewDrawer = nullptr, int32 StereoViewIndex = INDEX_NONE) override;
	virtual bool CalcSceneViewInitOptions(FSceneViewInitOptions& OutInitOptions, FViewport* Viewport, FViewElementDrawer* ViewDrawer = nullptr, int32 StereoViewIndex = INDEX_NONE) override;
	virtual void GetViewPoint(FMinimalViewInfo& OutViewInfo) const override;
	virtual void CleanupViewState(FStringView MidParentRootPath = {}) override;
	virtual void PlayerRemoved() override;

	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
#pragma endregion

private:
#pragma region "Private Variables"
	TOptional<FBroadcastWorldView> BroadcastView;

	//방송 화면 전용 이력(TSR, 노출). 본 화면의 이력은 그대로 남겨 둠
	FSceneViewStateReference BroadcastViewState;

	//방송 화면을 계산하는 동안에만 true. 상호작용 판정 같은 다른 곳의 시점 조회에는 영향 없음
	bool bCalculatingBroadcastView = false;

	//다음에 그리는 프레임을 장면 전환으로 처리
	bool bCutNextFrame = false;

	bool bBroadcastViewDrawn = false;
#pragma endregion
};
