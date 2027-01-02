// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/StreamLocalPlayer.h"
#include "Camera/CameraTypes.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "LegacyScreenPercentageDriver.h"
#include "SceneInterface.h"
#include "SceneView.h"
#include "UnrealClient.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamLocalPlayer, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamLocalPlayer, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UStreamLocalPlayer::SetBroadcastView(const FBroadcastWorldView& InView)
{
	if (!BroadcastView.IsSet() || BroadcastView->ViewActor != InView.ViewActor)
	{
		bCutNextFrame = true;
		bBroadcastViewDrawn = false;
		DEBUG_LOG(TEXT("방송 카메라로 그리기: %s, %s"), *GetNameSafe(InView.ViewActor.Get()), *InView.PixelRect.ToString());
	}

	BroadcastView = InView;
}

void UStreamLocalPlayer::ClearBroadcastView()
{
	if (BroadcastView.IsSet())
	{
		BroadcastView.Reset();
		//보지 않는 동안에는 이력 텍스처를 들고 있지 않음
		BroadcastViewState.Destroy();
		bCutNextFrame = true;
		DEBUG_LOG(TEXT("플레이어 시점으로 그리기"));
	}
}

FSceneView* UStreamLocalPlayer::CalcSceneView(FSceneViewFamily* ViewFamily, FVector& OutViewLocation, FRotator& OutViewRotation, FViewport* Viewport, FViewElementDrawer* ViewDrawer, int32 StereoViewIndex)
{
	//레벨이 바뀌어도 로컬 플레이어는 남으므로, 사라진 카메라의 자리를 계속 그리지 않게 함
	if (BroadcastView.IsSet() && !BroadcastView->ViewActor.IsValid())
	{
		ClearBroadcastView();
	}

	const FIntPoint ViewportSize = Viewport ? Viewport->GetSizeXY() : FIntPoint::ZeroValue;

	if (!BroadcastView.IsSet() || ViewportSize.X <= 0 || ViewportSize.Y <= 0)
	{
		FSceneView* View = Super::CalcSceneView(ViewFamily, OutViewLocation, OutViewRotation, Viewport, ViewDrawer, StereoViewIndex);
		bCutNextFrame = bCutNextFrame && !View;
		return View;
	}

	//창 크기가 바뀐 프레임에는 영역이 뷰포트를 벗어날 수 있음
	FIntRect Rect = BroadcastView->PixelRect;
	Rect.Clip(FIntRect(FIntPoint::ZeroValue, ViewportSize));

	//플레이어의 영역은 UI 배치에도 쓰이므로 계산하는 동안에만 바꿈. 엔진이 소수점을 버려 1픽셀 작아지지 않게 조금 더함
	constexpr double PixelBias = 0.25;
	const TGuardValue<FVector2D> OriginGuard(Origin, FVector2D((Rect.Min.X + PixelBias) / ViewportSize.X, (Rect.Min.Y + PixelBias) / ViewportSize.Y));
	const TGuardValue<FVector2D> SizeGuard(Size, FVector2D((Rect.Width() + PixelBias) / ViewportSize.X, (Rect.Height() + PixelBias) / ViewportSize.Y));
	const TGuardValue<bool> ViewGuard(bCalculatingBroadcastView, true);
	FSceneView* View = Super::CalcSceneView(ViewFamily, OutViewLocation, OutViewRotation, Viewport, ViewDrawer, StereoViewIndex);

	if (!View)
	{
		return nullptr;
	}

	bCutNextFrame = false;
	bBroadcastViewDrawn = true;

	//동적 해상도가 먼저 정했으면 그대로 둠. 나머지는 엔진의 기본 계산에 배율만 곱함
	if (ViewportClient && ViewFamily->EngineShowFlags.ScreenPercentage && !ViewFamily->GetScreenPercentageInterface())
	{
		FStaticResolutionFractionHeuristic Heuristic;
		Heuristic.Settings.PullRunTimeRenderingSettings(ViewportClient->GetViewStatusForScreenPercentage());
		Heuristic.PullViewFamilyRenderingSettings(*ViewFamily);
		Heuristic.DPIScale = ViewportClient->GetDPIScale();
		const float BaseFraction = Heuristic.ResolveResolutionFraction();
		const float Fraction = FMath::Clamp(BaseFraction * BroadcastView->ResolutionScale, ISceneViewFamilyScreenPercentage::kMinResolutionFraction, FMath::Max(BaseFraction, 1.f));
		ViewFamily->SetScreenPercentageInterface(new FLegacyScreenPercentageDriver(*ViewFamily, Fraction));
	}

	return View;
}

bool UStreamLocalPlayer::CalcSceneViewInitOptions(FSceneViewInitOptions& OutInitOptions, FViewport* Viewport, FViewElementDrawer* ViewDrawer, int32 StereoViewIndex)
{
	if (!Super::CalcSceneViewInitOptions(OutInitOptions, Viewport, ViewDrawer, StereoViewIndex))
	{
		return false;
	}

	OutInitOptions.bInCameraCut |= bCutNextFrame;

	if (!bCalculatingBroadcastView)
	{
		return true;
	}

	if (!BroadcastViewState.GetReference())
	{
		BroadcastViewState.Allocate(GetWorld()->GetFeatureLevel());
	}

	OutInitOptions.SceneViewStateInterface = BroadcastViewState.GetReference();
	OutInitOptions.ViewActor = BroadcastView->ViewActor.Get();
	//졸음·수면의 어두워짐은 플레이어의 눈에만 적용
	OutInitOptions.OverlayColor = FLinearColor::Transparent;
	OutInitOptions.ColorScale = FLinearColor::White;

	for (const TWeakObjectPtr<UPrimitiveComponent>& Component : BroadcastView->HiddenComponents)
	{
		if (Component.IsValid())
		{
			OutInitOptions.HiddenPrimitives.Add(Component->GetPrimitiveSceneId());
		}
	}

	return true;
}

void UStreamLocalPlayer::GetViewPoint(FMinimalViewInfo& OutViewInfo) const
{
	if (!bCalculatingBroadcastView)
	{
		Super::GetViewPoint(OutViewInfo);
		return;
	}

	OutViewInfo = FMinimalViewInfo();
	OutViewInfo.Location = BroadcastView->Location;
	OutViewInfo.Rotation = BroadcastView->Rotation;
	OutViewInfo.FOV = BroadcastView->FieldOfView;
	OutViewInfo.DesiredFOV = BroadcastView->FieldOfView;
	OutViewInfo.AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV;
}

void UStreamLocalPlayer::CleanupViewState(FStringView MidParentRootPath)
{
	Super::CleanupViewState(MidParentRootPath);

	if (FSceneViewStateInterface* State = BroadcastViewState.GetReference())
	{
		State->ClearMIDPool(MidParentRootPath);
	}
}

void UStreamLocalPlayer::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	if (FSceneViewStateInterface* State = CastChecked<UStreamLocalPlayer>(InThis)->BroadcastViewState.GetReference())
	{
		State->AddReferencedObjects(Collector);
	}

	Super::AddReferencedObjects(InThis, Collector);
}

void UStreamLocalPlayer::PlayerRemoved()
{
	ClearBroadcastView();
	Super::PlayerRemoved();
}
