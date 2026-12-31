// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastViewSubsystem.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastViewPlan.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "ContentStreaming.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UObject/UObjectIterator.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastViewSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastViewSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//본 화면 프레임 시간을 고르게 하는 시간. 찍는 프레임과 안 찍는 프레임이 섞여 평균이 되도록 찍는 간격보다 길게 둠
	constexpr float FrameSmoothSeconds = 0.5f;

	//휴대 화면을 열 때 이동 평균의 시작값. 여는 순간의 끊김을 느린 PC로 보지 않게 함
	constexpr float InitialFrameSeconds = 1.f / 60.f;

	//환경광은 본 화면을 그릴 때만 16프레임에 나눠 갱신됨(ReflectionEnvironmentRealTimeCapture.cpp. 하늘 3, 구름 3, 나머지 10)
	//가려질 때 하다 만 갱신은 옛 하늘로 끝나므로 그다음 한 바퀴까지 그림
	constexpr int32 AmbientRefreshFrameCount = 34;

	//방송 카메라 위치를 텍스처 스트리밍에 남겨 두는 시간. 화면 여러 개를 번갈아 찍는 간격보다 길게 둠
	constexpr float StreamingViewSeconds = 2.f;

	//먼 숲(FT_Hemlock_*_Far)의 바람 거리(cm). 가까운 나무와 메시가 같아 이 값으로 구분
	constexpr int32 FarForestWindDistance = 100;

	//그래픽 단계별 값은 Config/DefaultScalability.ini의 EffectsQuality에서 지정. 그림자만 ShadowQuality
	TAutoConsoleVariable<float> CVarResolutionScale(
		TEXT("Stream.BroadcastView.ResolutionScale"),
		1.f,
		TEXT("방송 화면 렌더 타깃의 가로·세로 해상도 비율(0.1~1)"),
		ECVF_Scalability);

	TAutoConsoleVariable<float> CVarRateScale(
		TEXT("Stream.BroadcastView.RateScale"),
		1.f,
		TEXT("방송 화면을 새로 찍는 빈도 비율(0.1~1). 본 화면을 가리는 PC 전체 화면에는 적용하지 않음"),
		ECVF_Scalability);

	TAutoConsoleVariable<int32> CVarShadows(
		TEXT("Stream.BroadcastView.Shadows"),
		2,
		TEXT("방송 화면에 동적 그림자를 그릴 채널(0 없음, 1 그림자가 꼭 필요한 카메라만, 2 전부)"),
		ECVF_Scalability);

	TAutoConsoleVariable<float> CVarLODScale(
		TEXT("Stream.BroadcastView.LODScale"),
		1.f,
		TEXT("방송 화면의 LOD 거리 배율. 클수록 가까이에서도 낮은 LOD 사용. 식생과 풀에는 적용되지 않음"),
		ECVF_Scalability);

	TAutoConsoleVariable<int32> CVarFullDetail(
		TEXT("Stream.BroadcastView.FullDetail"),
		1,
		TEXT("0이면 방송 화면에서 블룸, 먼 숲, 튜닝 데이터의 SkippedFoliage에 적은 식생을 뺌. 본 화면과 PC 전체 화면에는 적용하지 않음"),
		ECVF_Scalability);

	FIntPoint GetTargetSize(const FBroadcastViewTuning& Tuning)
	{
		const float Scale = FMath::Clamp(CVarResolutionScale.GetValueOnGameThread(), 0.1f, 1.f);
		return FIntPoint(FMath::Max(FMath::RoundToInt32(Tuning.Resolution.X * Scale), 16), FMath::Max(FMath::RoundToInt32(Tuning.Resolution.Y * Scale), 16));
	}
}

void UBroadcastViewSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Simulation = Collection.InitializeDependency<UBroadcastSimSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();
	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UBroadcastViewSubsystem::HandleLevelAdded);
}

bool UBroadcastViewSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UBroadcastViewSubsystem::IsTickable() const
{
	return IsInitialized() && bWatching;
}

TStatId UBroadcastViewSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBroadcastViewSubsystem, STATGROUP_Tickables);
}

void UBroadcastViewSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	//Release 없이 사라진 위젯이 본 화면을 꺼 둔 채로 남지 않게 함
	if (!Viewer.IsValid())
	{
		StopWatching();
		return;
	}

	const FBroadcastViewTuning& Tuning = UStreamTuningData::Get()->BroadcastView;
	//본 화면을 그리지 않는 동안에는 GPU가 비므로 단계와 상관없이 원래 빈도로 찍음
	const float RateScale = bWorldViewCovered ? 1.f : FMath::Clamp(CVarRateScale.GetValueOnGameThread(), 0.1f, 1.f);
	SmoothedFrameSeconds = SmoothedFrameSeconds > 0.f ? SmoothedFrameSeconds : FMath::Min(DeltaTime, InitialFrameSeconds);
	//저장·로딩 같은 한 번의 멈춤을 느린 PC로 보지 않게 평균의 두 배까지만 반영
	const float FrameSample = FMath::Min(DeltaTime, SmoothedFrameSeconds * 2.f);
	SmoothedFrameSeconds = FMath::Lerp(SmoothedFrameSeconds, FrameSample, 1.f - FMath::Exp(-FrameSample / FrameSmoothSeconds));
	//본 화면을 먼저 지키려고, 프레임이 모자란 만큼 겹쳐 찍는 빈도를 줄임
	const float Slowdown = bWorldViewCovered ? 1.f : BroadcastViewPlan::GetSlowdown(SmoothedFrameSeconds, GEngine ? GEngine->GetMaxFPS() : 0.f);
	TArray<const AChannelStation*, TInlineAllocator<8>> Stations;
	TArray<FBroadcastFeedTiming, TInlineAllocator<8>> Timings;

	for (FBroadcastFeed& Feed : Feeds)
	{
		const AChannelStation* Station = FindOpenedStation(Feed.ChannelId);
		const bool bOnAir = Station && Station->IsBroadcasting();
		Feed.ElapsedSeconds += DeltaTime;
		Feed.bHasPicture = Feed.bHasPicture && bOnAir;

		FBroadcastFeedTiming& Timing = Timings.AddDefaulted_GetRef();
		Timing.ElapsedSeconds = Feed.ElapsedSeconds;
		const bool bFocused = Feed.ChannelId == FocusedChannelId;
		const float BaseInterval = (bFocused ? Tuning.CaptureInterval : Tuning.BackgroundCaptureInterval) / RateScale;
		const float SlowestInterval = FMath::Max(Tuning.SlowestCaptureInterval * (bFocused ? 1.f : 2.f), BaseInterval);
		const float Interval = FMath::Min(BaseInterval * Slowdown, SlowestInterval);
		Timing.Interval = BroadcastViewPlan::GetDueSeconds(Interval, DeltaTime);
		Timing.bOnAir = bOnAir;
		Timing.bHasPicture = Feed.bHasPicture;
		Stations.Add(Station);
	}

	//본 화면과 겹쳐 그릴 때는 찍은 다음 프레임을 비워, 느린 PC나 화면이 여러 개일 때도 매 프레임 찍지 않게 함
	const bool bSkipFrame = bCapturedLastFrame && !bWorldViewCovered;
	bCapturedLastFrame = false;

	if (bSkipFrame)
	{
		return;
	}

	const int32 Picked = BroadcastViewPlan::PickNext(Timings);
	const bool bCaptureWaiting = Feeds.IsValidIndex(Picked);

	//가려진 본 화면을 그리는 프레임에는 캡처를 겹치지 않음
	if (bWorldViewCovered && UpdateCoveredWorldView(DeltaTime, bCaptureWaiting))
	{
		return;
	}

	if (bCaptureWaiting)
	{
		CaptureFeed(*Stations[Picked], Feeds[Picked]);
		bCapturedLastFrame = true;
	}
}

void UBroadcastViewSubsystem::Watch(const UObject& InViewer, TConstArrayView<FName> ChannelIds)
{
	if (bWatching && Viewer != &InViewer)
	{
		StopWatching();
	}

	Viewer = &InViewer;
	bWatching = true;
	TArray<FBroadcastFeed> OldFeeds = MoveTemp(Feeds);
	Feeds.Reset();

	for (const FName& ChannelId : ChannelIds)
	{
		const int32 OldIndex = OldFeeds.IndexOfByPredicate([ChannelId](const FBroadcastFeed& Feed) { return Feed.ChannelId == ChannelId; });
		FBroadcastFeed NewFeed;

		if (OldFeeds.IsValidIndex(OldIndex))
		{
			Feeds.Add(OldFeeds[OldIndex]);
			OldFeeds.RemoveAtSwap(OldIndex);
		}
		else if (CreateFeed(ChannelId, NewFeed))
		{
			Feeds.Add(NewFeed);
		}
	}

	DestroyCaptures(OldFeeds);
	DEBUG_LOG(TEXT("방송 화면 %d개 보기: %s"), Feeds.Num(), *GetNameSafe(&InViewer));
}

void UBroadcastViewSubsystem::SetWorldViewCovered(const UObject& InViewer, bool bCovered)
{
	if (!bWatching || Viewer != &InViewer || bWorldViewCovered == bCovered)
	{
		return;
	}

	bWorldViewCovered = bCovered;
	bCoveredWorldDrawn = false;
	WorldHiddenSeconds = 0.f;
	WorldRefreshedMinutes = Clock->GetSmoothTotalMinutes();
	WorldRefreshFrames = 0;
	SmoothedFrameSeconds = 0.f;
	SetWorldRendering(!bCovered);
}

bool UBroadcastViewSubsystem::UpdateCoveredWorldView(float DeltaTime, bool bCaptureWaiting)
{
	const FBroadcastViewTuning& Tuning = UStreamTuningData::Get()->BroadcastView;

	if (WorldRefreshFrames <= 0 && Tuning.AmbientRefreshInterval > 0.f)
	{
		const double GameMinutes = Clock->GetSmoothTotalMinutes();
		WorldHiddenSeconds += DeltaTime;

		//저장을 불러오면 시각이 뒤로 갈 수도 있음
		if (WorldHiddenSeconds >= Tuning.AmbientRefreshInterval || FMath::Abs(GameMinutes - WorldRefreshedMinutes) >= Tuning.AmbientRefreshGameMinutes)
		{
			WorldHiddenSeconds = 0.f;
			WorldRefreshedMinutes = GameMinutes;
			WorldRefreshFrames = AmbientRefreshFrameCount;
		}
	}

	//찍을 채널이 밀려 있으면 번갈아 그려 방송 화면이 멈추지 않게 함
	bCoveredWorldDrawn = WorldRefreshFrames > 0 && !(bCaptureWaiting && bCoveredWorldDrawn);

	if (bCoveredWorldDrawn)
	{
		--WorldRefreshFrames;
	}

	SetWorldRendering(bCoveredWorldDrawn);
	return bCoveredWorldDrawn;
}

void UBroadcastViewSubsystem::SetWorldRendering(bool bEnabled) const
{
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->bDisableWorldRendering = !bEnabled;
	}
}

UTexture* UBroadcastViewSubsystem::GetPicture(FName ChannelId) const
{
	const FBroadcastFeed* Feed = Feeds.FindByPredicate([ChannelId](const FBroadcastFeed& Other) { return Other.ChannelId == ChannelId; });
	return Feed && Feed->bHasPicture ? Feed->RenderTarget : nullptr;
}

TArray<FName> UBroadcastViewSubsystem::GetOpenedChannels() const
{
	TArray<FName> Result;

	for (const FChannelState& Channel : Progress->GetChannels())
	{
		if (FindOpenedStation(Channel.ChannelId))
		{
			Result.Add(Channel.ChannelId);
		}
	}

	return Result;
}

AChannelStation* UBroadcastViewSubsystem::FindOpenedStation(FName ChannelId) const
{
	AChannelStation* Station = Simulation->FindStation(ChannelId);
	return Station && Station->IsOpened() ? Station : nullptr;
}

bool UBroadcastViewSubsystem::CreateFeed(FName ChannelId, FBroadcastFeed& OutFeed)
{
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	OutFeed.ChannelId = ChannelId;
	OutFeed.Capture = GetWorld()->SpawnActor<ASceneCapture2D>(Params);

	if (!OutFeed.Capture)
	{
		return false;
	}

	USceneCaptureComponent2D* Component = OutFeed.Capture->GetCaptureComponent2D();
	Component->bCaptureEveryFrame = false;
	Component->bCaptureOnMovement = false;
	//캡처 사이에도 그림자 캐시를 재사용
	Component->bAlwaysPersistRenderingState = true;
	//톤 커브만 적용한 선형 값을 담음. FinalColorLDR은 선형 타깃에 2.2 제곱 후 sRGB로 바꿔 담아 어두운 곳이 까맣게 눌림
	Component->CaptureSource = ESceneCaptureSource::SCS_FinalToneCurveHDR;

	//작고 드문드문 갱신되는 화면이라 이전 프레임을 쌓는 기능과 비싼 간접광·화면 공간 효과를 뺌
	FEngineShowFlags& ShowFlags = Component->ShowFlags;
	ShowFlags.SetTemporalAA(false);
	ShowFlags.SetMotionBlur(false);
	ShowFlags.SetLumenGlobalIllumination(false);
	ShowFlags.SetLumenReflections(false);
	ShowFlags.SetScreenSpaceReflections(false);
	ShowFlags.SetAmbientOcclusion(false);
	ShowFlags.SetDistanceFieldAO(false);
	ShowFlags.SetVolumetricFog(false);
	ShowFlags.SetContactShadows(false);
	ShowFlags.SetCapsuleShadows(false);
	ShowFlags.SetDepthOfField(false);
	ShowFlags.SetLensFlares(false);

	//알파가 없는 형식이라 UI에서 투명해지지 않고, 선형으로 담아 UI가 감마를 한 번만 적용
	const FIntPoint Size = GetTargetSize(UStreamTuningData::Get()->BroadcastView);
	OutFeed.RenderTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
	OutFeed.RenderTarget->ClearColor = FLinearColor::Black;
	OutFeed.RenderTarget->InitCustomFormat(Size.X, Size.Y, PF_FloatR11G11B10, true);
	Component->TextureTarget = OutFeed.RenderTarget;
	return true;
}

void UBroadcastViewSubsystem::CaptureFeed(const AChannelStation& Station, FBroadcastFeed& Feed) const
{
	UBroadcastCameraComponent* Camera = Station.GetBroadcastCamera();
	USceneCaptureComponent2D* Component = Feed.Capture->GetCaptureComponent2D();
	//카메라 메시의 스케일이 캡처에 적용되지 않도록 위치와 회전만 사용
	Feed.Capture->SetActorLocationAndRotation(Camera->GetComponentLocation(), Camera->GetComponentRotation());
	Component->FOVAngle = Camera->GetFieldOfView();
	Component->LODDistanceFactor = FMath::Max(CVarLODScale.GetValueOnGameThread(), 0.1f);
	Component->ShowFlags.SetDynamicShadows(CVarShadows.GetValueOnGameThread() >= (Camera->NeedsShadows() ? 1 : 2));

	//PC 전체 화면은 본 화면을 그리지 않아 여유가 있고 화면도 크므로 빼지 않음
	const bool bFullDetail = bWorldViewCovered || CVarFullDetail.GetValueOnGameThread() != 0;
	Component->ShowFlags.SetBloom(bFullDetail);

	//식생은 월드 파티션 구역과 함께 들어오므로 레벨이 더해지면 숨길 목록을 다시 만듦
	if (!Feed.bHasPicture || Feed.bFullDetail != bFullDetail || (!bFullDetail && Feed.AddedLevelCount != AddedLevelCount))
	{
		UpdateHiddenComponents(Station, *Component, bFullDetail);
		Feed.bFullDetail = bFullDetail;
		Feed.AddedLevelCount = AddedLevelCount;
	}

	if (!Feed.bHasPicture)
	{
		Component->bCameraCutThisFrame = true;
	}

	//보는 중에 그래픽 단계를 바꿔도 다음 캡처부터 반영
	const FIntPoint Size = GetTargetSize(UStreamTuningData::Get()->BroadcastView);

	if (Feed.RenderTarget->SizeX != Size.X || Feed.RenderTarget->SizeY != Size.Y)
	{
		Feed.RenderTarget->ResizeTarget(Size.X, Size.Y);
	}

	//엔진은 본 화면 시점만 텍스처 스트리밍에 알림. 알리지 않으면 플레이어가 멀 때 방송 화면 앞쪽 텍스처가 흐려짐
	const float HalfFOV = FMath::DegreesToRadians(FMath::Clamp(Component->FOVAngle, 1.f, 170.f) * 0.5f);
	IStreamingManager::Get().AddViewInformation(Camera->GetComponentLocation(), Size.X, Size.X / FMath::Tan(HalfFOV), 1.f, false, StreamingViewSeconds, nullptr, GetWorld());

	//예약한 캡처는 본 화면을 그릴 때 처리되므로, 본 화면을 그리지 않는 동안에는 바로 찍음
	if (bWorldViewCovered)
	{
		Component->CaptureScene();
	}
	else
	{
		Component->CaptureSceneDeferred();
	}

	Feed.ElapsedSeconds = 0.f;
	Feed.bHasPicture = true;
}

void UBroadcastViewSubsystem::HandleLevelAdded(ULevel* Level, UWorld* World)
{
	if (World == GetWorld())
	{
		++AddedLevelCount;
	}
}

void UBroadcastViewSubsystem::UpdateHiddenComponents(const AChannelStation& Station, USceneCaptureComponent2D& Component, bool bFullDetail) const
{
	Component.ClearHiddenComponents();

	//카메라 자신의 메시가 렌즈 앞을 가리지 않게 함
	Component.HideComponent(Station.GetBroadcastCamera());

	for (UPrimitiveComponent* Part : Station.GetCameraParts())
	{
		Component.HideComponent(Part);
	}

	if (bFullDetail)
	{
		return;
	}

	const TArray<TSoftObjectPtr<UStaticMesh>>& SkippedFoliage = UStreamTuningData::Get()->BroadcastView.SkippedFoliage;
	int32 FarForestCount = 0;
	int32 SkippedCount = 0;

	for (UInstancedStaticMeshComponent* Foliage : TObjectRange<UInstancedStaticMeshComponent>())
	{
		//충돌이 있는 것은 플레이어가 닿는 곳에 놓은 것이라 남김
		if (Foliage->GetWorld() != GetWorld() || Foliage->IsCollisionEnabled())
		{
			continue;
		}

		const bool bFarForest = Foliage->WorldPositionOffsetDisableDistance == FarForestWindDistance;

		if (bFarForest || SkippedFoliage.Contains(TSoftObjectPtr<UStaticMesh>(Foliage->GetStaticMesh())))
		{
			Component.HideComponent(Foliage);
			++(bFarForest ? FarForestCount : SkippedCount);
		}
	}

	//먼 숲이 0개면 폴리지 타입의 바람 거리가 FarForestWindDistance와 달라졌는지 확인
	DEBUG_LOG(TEXT("방송 화면에서 뺀 식생 컴포넌트: 먼 숲 %d개, 목록 %d개"), FarForestCount, SkippedCount);
}

void UBroadcastViewSubsystem::Release(const UObject& InViewer)
{
	if (bWatching && Viewer == &InViewer)
	{
		StopWatching();
	}
}

void UBroadcastViewSubsystem::StopWatching()
{
	if (bWorldViewCovered)
	{
		bWorldViewCovered = false;
		SetWorldRendering(true);
	}

	DestroyCaptures(Feeds);
	Feeds.Reset();
	Viewer.Reset();
	bWatching = false;
	SmoothedFrameSeconds = 0.f;
	bCapturedLastFrame = false;
	DEBUG_LOG(TEXT("방송 화면 닫기"));
}

void UBroadcastViewSubsystem::DestroyCaptures(TConstArrayView<FBroadcastFeed> OldFeeds)
{
	//렌더 타깃은 위젯이 아직 그리고 있을 수 있어 직접 지우지 않고 가비지 컬렉션에 맡김
	for (const FBroadcastFeed& Feed : OldFeeds)
	{
		if (Feed.Capture)
		{
			Feed.Capture->Destroy();
		}
	}
}

void UBroadcastViewSubsystem::Deinitialize()
{
	if (bWatching)
	{
		StopWatching();
	}

	FWorldDelegates::LevelAddedToWorld.RemoveAll(this);
	Super::Deinitialize();
}
