// Fill out your copyright notice in the Description page of Project Settings.

#include "Settings/StreamGameUserSettings.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Scalability.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamGameUserSettings, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamGameUserSettings, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//첫 실행의 그래픽 단계(중간)와 프레임 제한
	constexpr int32 DefaultQualityLevel = 1;
	constexpr float DefaultFrameLimit = 60.f;

	//단계별 배율(DefaultScalability.ini)이 60fps를 내도록 맞춘 출력 해상도
	constexpr float BaseOutputPixels = 1920.f * 1080.f;

	//자동 배율의 하한(%). 낮음은 화질보다 속도가 먼저라 더 낮춤
	constexpr float MinAutoScale = 50.f;
	constexpr float MinAutoScaleLow = 33.3f;

	//창 모드로 바꿀 때의 크기. 화면이 작으면 화면의 일정 비율 안으로 줄임
	const FIntPoint WindowedResolution(1600, 900);
	constexpr float MaxWindowedScreenRatio = 0.85f;

	FIntPoint GetWindowedResolution(const FIntPoint& Desktop)
	{
		const float Fit = MaxWindowedScreenRatio * FMath::Min(static_cast<float>(Desktop.X) / WindowedResolution.X, static_cast<float>(Desktop.Y) / WindowedResolution.Y);
		const float Scale = Fit > 0.f ? FMath::Min(Fit, 1.f) : 1.f;
		return FIntPoint(FMath::RoundToInt(WindowedResolution.X * Scale), FMath::RoundToInt(WindowedResolution.Y * Scale));
	}
}

UStreamGameUserSettings* UStreamGameUserSettings::Get()
{
	UStreamGameUserSettings* Settings = GEngine ? Cast<UStreamGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
	return Settings ? Settings : GetMutableDefault<UStreamGameUserSettings>();
}

void UStreamGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();

	FrameRateLimit = DefaultFrameLimit;
	MasterVolume = 1.f;
	MouseSensitivity = 1.f;
	bShowMissions = true;
	ResolutionScaleMode = EStreamResolutionScale::Auto;
	FieldOfView = 90.f;
	BackgroundFrameLimit = 30;
	bBackgroundSound = true;
	bQualityInitialized = false;
}

void UStreamGameUserSettings::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	SetMasterVolume(MasterVolume);
	SetMouseSensitivity(MouseSensitivity);
	SetBackgroundFrameLimit(BackgroundFrameLimit);
	FieldOfView = FMath::Clamp(FieldOfView, MinFieldOfView, MaxFieldOfView);
}

void UStreamGameUserSettings::InitializeQuality()
{
	//에디터의 단계는 에디터 모듈이 정함
	if (bQualityInitialized || GIsEditor)
	{
		return;
	}

	SetQualityLevel(DefaultQualityLevel);
	SetFrameLimit(DefaultFrameLimit);
	SaveSettings();
}

int32 UStreamGameUserSettings::GetQualityLevel() const
{
	const Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	Scalability::FQualityLevels Expected;
	Expected.SetFromSingleQualityLevel(GetBaseLevel());
	Expected.ResolutionQuality = Levels.ResolutionQuality;
	return Expected == Levels ? GetBaseLevel() : INDEX_NONE;
}

void UStreamGameUserSettings::SetQualityLevel(int32 Level)
{
	const int32 AppliedLevel = FMath::Clamp(Level, 0, QualityLevelCount - 1);
	Scalability::FQualityLevels Levels;
	Levels.SetFromSingleQualityLevel(AppliedLevel);
	Levels.ResolutionQuality = GetResolutionScale(ResolutionScaleMode, AppliedLevel);
	ApplyQualityLevels(Levels);
	DEBUG_LOG(TEXT("그래픽 단계 %d 적용"), AppliedLevel);
}

int32 UStreamGameUserSettings::GetGroupLevel(EStreamQualityGroup Group) const
{
	const Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();

	switch (Group)
	{
	case EStreamQualityGroup::Shadow:
		return Levels.ShadowQuality;
	case EStreamQualityGroup::Foliage:
		//지형 풀의 층은 시야 거리 그룹에 있어 둘이 같아야 한 단계로 봄
		return Levels.FoliageQuality == Levels.ViewDistanceQuality ? Levels.FoliageQuality : INDEX_NONE;
	case EStreamQualityGroup::Effects:
		return Levels.EffectsQuality;
	case EStreamQualityGroup::Texture:
		return Levels.TextureQuality;
	}

	return INDEX_NONE;
}

void UStreamGameUserSettings::SetGroupLevel(EStreamQualityGroup Group, int32 Level)
{
	const int32 AppliedLevel = FMath::Clamp(Level, 0, QualityLevelCount - 1);
	Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();

	switch (Group)
	{
	case EStreamQualityGroup::Shadow:
		Levels.ShadowQuality = AppliedLevel;
		break;
	case EStreamQualityGroup::Foliage:
		Levels.FoliageQuality = AppliedLevel;
		Levels.ViewDistanceQuality = AppliedLevel;
		break;
	case EStreamQualityGroup::Effects:
		Levels.EffectsQuality = AppliedLevel;
		break;
	case EStreamQualityGroup::Texture:
		Levels.TextureQuality = AppliedLevel;
		break;
	}

	const bool bAllSame = Levels.ShadowQuality == AppliedLevel && Levels.FoliageQuality == AppliedLevel && Levels.ViewDistanceQuality == AppliedLevel
		&& Levels.EffectsQuality == AppliedLevel && Levels.TextureQuality == AppliedLevel;

	if (bAllSame)
	{
		SetQualityLevel(AppliedLevel);
		return;
	}

	ApplyQualityLevels(Levels);
	DEBUG_LOG(TEXT("그래픽 항목 %d를 단계 %d로 적용"), static_cast<int32>(Group), AppliedLevel);
}

void UStreamGameUserSettings::ApplyQualityLevels(const Scalability::FQualityLevels& Levels)
{
	//에디터에서는 단계가 다른 파일에 저장되므로 기록하지 않음. 기록하면 독립 실행이 기본 단계를 건너뜀
	bQualityInitialized |= !GIsEditor;
	ScalabilityQuality = Levels;
	Scalability::SetQualityLevels(ScalabilityQuality);
	OnResolutionScaleChanged.Broadcast();
}

int32 UStreamGameUserSettings::GetBaseLevel() const
{
	//안티앨리어싱 그룹은 메뉴에서 따로 고르지 않음
	return Scalability::GetQualityLevels().AntiAliasingQuality;
}

float UStreamGameUserSettings::GetResolutionScale(EStreamResolutionScale Mode, int32 Level) const
{
	switch (Mode)
	{
	case EStreamResolutionScale::Performance:
		return 50.f;
	case EStreamResolutionScale::Balanced:
		return 58.3f;
	case EStreamResolutionScale::Quality:
		return 66.7f;
	case EStreamResolutionScale::Native:
		return 100.f;
	default:
		break;
	}

	Scalability::FQualityLevels Levels;
	Levels.SetFromSingleQualityLevel(Level);
	const float BaseScale = Levels.ResolutionQuality;
	const float OutputPixels = static_cast<float>(OutputResolution.X) * OutputResolution.Y;

	if (OutputPixels <= BaseOutputPixels)
	{
		return BaseScale;
	}

	//그리는 픽셀 수가 기준 해상도에서와 같아지는 배율
	const float SameCostScale = BaseScale * FMath::Sqrt(BaseOutputPixels / OutputPixels);
	return FMath::Min(BaseScale, FMath::Max(SameCostScale, Level > 0 ? MinAutoScale : MinAutoScaleLow));
}

void UStreamGameUserSettings::SetResolutionScaleMode(EStreamResolutionScale Mode)
{
	ResolutionScaleMode = Mode;
	ApplyResolutionScale();
}

void UStreamGameUserSettings::SetOutputResolution(const FIntPoint& Resolution)
{
	//최소화하면 크기가 0이 됨
	if (Resolution.X <= 0 || Resolution.Y <= 0)
	{
		return;
	}

	const bool bChanged = OutputResolution != Resolution;
	OutputResolution = Resolution;
	ApplyResolutionScale();

	if (bChanged)
	{
		//배율을 직접 고른 상태에서도 메뉴에 적힌 자동 배율의 값은 달라짐
		OnResolutionScaleChanged.Broadcast();
	}
}

void UStreamGameUserSettings::ApplyResolutionScale()
{
	Scalability::FQualityLevels Levels = Scalability::GetQualityLevels();
	const float Scale = GetResolutionScale(ResolutionScaleMode, GetBaseLevel());

	if (FMath::IsNearlyEqual(Levels.ResolutionQuality, Scale, 0.05f))
	{
		return;
	}

	Levels.ResolutionQuality = Scale;
	ScalabilityQuality = Levels;
	Scalability::SetQualityLevels(ScalabilityQuality);
	OnResolutionScaleChanged.Broadcast();
	DEBUG_LOG(TEXT("해상도 배율 %.1f%% 적용 (출력 %dx%d)"), Scale, OutputResolution.X, OutputResolution.Y);
}

void UStreamGameUserSettings::SetVerticalSyncEnabled(bool bEnabled)
{
	SetVSyncEnabled(bEnabled);

	if (IConsoleVariable* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
	{
		VSync->Set(bEnabled ? 1 : 0, ECVF_SetByGameSetting);
	}
}

void UStreamGameUserSettings::SetFieldOfView(float Degrees)
{
	FieldOfView = FMath::Clamp(Degrees, MinFieldOfView, MaxFieldOfView);
	OnFieldOfViewChanged.Broadcast();
}

float UStreamGameUserSettings::GetFrameLimit() const
{
	if (bInBackground)
	{
		return ForegroundFrameLimit;
	}

	return GEngine ? GEngine->GetMaxFPS() : FrameRateLimit;
}

void UStreamGameUserSettings::SetFrameLimit(float MaxFps)
{
	SetFrameRateLimit(MaxFps);

	if (bInBackground)
	{
		ForegroundFrameLimit = MaxFps;
	}
	else
	{
		SetFrameRateLimitCVar(MaxFps);
	}

	DEBUG_LOG(TEXT("프레임 제한 %.0f 적용 (0은 제한 없음)"), MaxFps);
}

void UStreamGameUserSettings::SetInBackground(bool bNewInBackground)
{
	if (bInBackground == bNewInBackground || !GEngine)
	{
		return;
	}

	if (bNewInBackground)
	{
		ForegroundFrameLimit = GEngine->GetMaxFPS();
		const bool bLowers = BackgroundFrameLimit > 0 && (ForegroundFrameLimit <= 0.f || BackgroundFrameLimit < ForegroundFrameLimit);
		SetFrameRateLimitCVar(bLowers ? BackgroundFrameLimit : ForegroundFrameLimit);
	}
	else
	{
		SetFrameRateLimitCVar(ForegroundFrameLimit);
	}

	bInBackground = bNewInBackground;
	DEBUG_LOG(TEXT("창 %s, 프레임 제한 %.0f"), bInBackground ? TEXT("비활성") : TEXT("활성"), GEngine->GetMaxFPS());
}

void UStreamGameUserSettings::SetBackgroundSoundEnabled(bool bEnabled)
{
	bBackgroundSound = bEnabled;
	ApplyBackgroundSound();
}

void UStreamGameUserSettings::ApplyBackgroundSound() const
{
	//에디터는 자체 설정(배경에서 오디오 허용)을 따름
	if (!GIsEditor)
	{
		FApp::SetUnfocusedVolumeMultiplier(bBackgroundSound ? 1.f : 0.f);
	}
}

void UStreamGameUserSettings::SetFullscreenEnabled(bool bEnabled)
{
	SetFullscreenMode(bEnabled ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	SetScreenResolution(bEnabled ? GetDesktopResolution() : GetWindowedResolution(GetDesktopResolution()));
	ApplyResolutionSettings(false);
	ConfirmVideoMode();
}

void UStreamGameUserSettings::SetMasterVolume(float Volume)
{
	MasterVolume = FMath::Clamp(Volume, 0.f, 1.f);
}

void UStreamGameUserSettings::ApplyMasterVolume(const UWorld& World) const
{
	if (FAudioDeviceHandle AudioDevice = World.GetAudioDevice())
	{
		AudioDevice->SetTransientPrimaryVolume(MasterVolume);
	}
}

void UStreamGameUserSettings::SetMouseSensitivity(float Sensitivity)
{
	MouseSensitivity = FMath::Clamp(Sensitivity, MinMouseSensitivity, MaxMouseSensitivity);
}
