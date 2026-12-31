// Fill out your copyright notice in the Description page of Project Settings.

#include "Settings/StreamGameUserSettings.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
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
	bQualityInitialized = false;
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
	return Scalability::GetQualityLevels().GetSingleQualityLevel();
}

void UStreamGameUserSettings::SetQualityLevel(int32 Level)
{
	//에디터에서는 단계가 다른 파일에 저장되므로 기록하지 않음. 기록하면 독립 실행이 기본 단계를 건너뜀
	bQualityInitialized |= !GIsEditor;
	const int32 AppliedLevel = FMath::Clamp(Level, 0, QualityLevelCount - 1);
	ScalabilityQuality.SetFromSingleQualityLevel(AppliedLevel);
	Scalability::SetQualityLevels(ScalabilityQuality);
	DEBUG_LOG(TEXT("그래픽 단계 %d 적용"), AppliedLevel);
}

float UStreamGameUserSettings::GetFrameLimit() const
{
	return GEngine ? GEngine->GetMaxFPS() : FrameRateLimit;
}

void UStreamGameUserSettings::SetFrameLimit(float MaxFps)
{
	SetFrameRateLimit(MaxFps);
	SetFrameRateLimitCVar(MaxFps);
	DEBUG_LOG(TEXT("프레임 제한 %.0f 적용 (0은 제한 없음)"), MaxFps);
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
