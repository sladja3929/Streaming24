// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastViewSubsystem.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/ChannelStation.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Progress/StreamProgressSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastViewSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastViewSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//그래픽 단계별 값은 Config/DefaultScalability.ini의 EffectsQuality에서 지정
	TAutoConsoleVariable<float> CVarResolutionScale(
		TEXT("Stream.BroadcastView.ResolutionScale"),
		1.f,
		TEXT("방송 화면 렌더 타깃의 가로·세로 해상도 비율(0.1~1)"),
		ECVF_Scalability);

	TAutoConsoleVariable<float> CVarRateScale(
		TEXT("Stream.BroadcastView.RateScale"),
		1.f,
		TEXT("방송 화면을 새로 찍는 빈도 비율(0.1~1)"),
		ECVF_Scalability);

	TAutoConsoleVariable<int32> CVarShadows(
		TEXT("Stream.BroadcastView.Shadows"),
		1,
		TEXT("방송 화면에 동적 그림자를 그릴지 여부(0 끔, 1 켬)"),
		ECVF_Scalability);

	TAutoConsoleVariable<float> CVarLODScale(
		TEXT("Stream.BroadcastView.LODScale"),
		1.f,
		TEXT("방송 화면의 LOD 거리 배율. 클수록 가까이에서도 낮은 LOD 사용"),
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
}

bool UBroadcastViewSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UBroadcastViewSubsystem::IsTickable() const
{
	return IsInitialized() && IsOpen();
}

TStatId UBroadcastViewSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBroadcastViewSubsystem, STATGROUP_Tickables);
}

void UBroadcastViewSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const AChannelStation* Station = GetViewedStation();

	if (!Station || !Station->IsBroadcasting())
	{
		bHasPicture = false;
		return;
	}

	ElapsedSeconds += DeltaTime;
	const float RateScale = FMath::Clamp(CVarRateScale.GetValueOnGameThread(), 0.1f, 1.f);

	//채널을 바꾸거나 방송을 켠 직후에는 간격을 기다리지 않음
	if (!bHasPicture || ElapsedSeconds >= UStreamTuningData::Get()->BroadcastView.CaptureInterval / RateScale)
	{
		CaptureStation(*Station);
	}
}

void UBroadcastViewSubsystem::Open()
{
	if (IsOpen())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Capture = GetWorld()->SpawnActor<ASceneCapture2D>(Params);

	if (!Capture)
	{
		return;
	}

	USceneCaptureComponent2D* Component = Capture->GetCaptureComponent2D();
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
	RenderTarget = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient);
	RenderTarget->ClearColor = FLinearColor::Black;
	RenderTarget->InitCustomFormat(Size.X, Size.Y, PF_FloatR11G11B10, true);
	Component->TextureTarget = RenderTarget;

	EnsureViewedChannel();
	bHasPicture = false;
	DEBUG_LOG(TEXT("방송 화면 열기: %s, %dx%d"), *ViewedChannelId.ToString(), Size.X, Size.Y);
}

void UBroadcastViewSubsystem::ViewChannel(FName ChannelId)
{
	if (ChannelId != ViewedChannelId && FindOpenedStation(ChannelId))
	{
		ViewedChannelId = ChannelId;
		bHasPicture = false;
	}
}

void UBroadcastViewSubsystem::EnsureViewedChannel()
{
	if (!IsOpen() || GetViewedStation())
	{
		return;
	}

	ViewedChannelId = NAME_None;
	bHasPicture = false;

	for (const FChannelState& Channel : Progress->GetChannels())
	{
		if (FindOpenedStation(Channel.ChannelId))
		{
			ViewedChannelId = Channel.ChannelId;
			break;
		}
	}
}

AChannelStation* UBroadcastViewSubsystem::GetViewedStation() const
{
	return IsOpen() ? FindOpenedStation(ViewedChannelId) : nullptr;
}

AChannelStation* UBroadcastViewSubsystem::FindOpenedStation(FName ChannelId) const
{
	AChannelStation* Station = Simulation->FindStation(ChannelId);
	return Station && Station->IsOpened() ? Station : nullptr;
}

void UBroadcastViewSubsystem::CaptureStation(const AChannelStation& Station)
{
	UBroadcastCameraComponent* Camera = Station.GetBroadcastCamera();
	USceneCaptureComponent2D* Component = Capture->GetCaptureComponent2D();
	//카메라 메시의 스케일이 캡처에 적용되지 않도록 위치와 회전만 사용
	Capture->SetActorLocationAndRotation(Camera->GetComponentLocation(), Camera->GetComponentRotation());
	Component->FOVAngle = Camera->GetFieldOfView();
	Component->LODDistanceFactor = FMath::Max(CVarLODScale.GetValueOnGameThread(), 0.1f);
	Component->ShowFlags.SetDynamicShadows(CVarShadows.GetValueOnGameThread() != 0);

	if (!bHasPicture)
	{
		//카메라 자신의 메시가 렌즈 앞을 가리지 않게 함
		Component->ClearHiddenComponents();
		Component->HideComponent(Camera);
		Component->bCameraCutThisFrame = true;
	}

	//보는 중에 그래픽 단계를 바꿔도 다음 캡처부터 반영
	const FIntPoint Size = GetTargetSize(UStreamTuningData::Get()->BroadcastView);

	if (RenderTarget->SizeX != Size.X || RenderTarget->SizeY != Size.Y)
	{
		RenderTarget->ResizeTarget(Size.X, Size.Y);
	}

	Component->CaptureSceneDeferred();
	ElapsedSeconds = 0.f;
	bHasPicture = true;
}

void UBroadcastViewSubsystem::Close()
{
	if (!IsOpen())
	{
		return;
	}

	Capture->Destroy();
	Capture = nullptr;
	RenderTarget->ReleaseResource();
	RenderTarget = nullptr;
	bHasPicture = false;
	DEBUG_LOG(TEXT("방송 화면 닫기"));
}

void UBroadcastViewSubsystem::Deinitialize()
{
	Close();

	Super::Deinitialize();
}
