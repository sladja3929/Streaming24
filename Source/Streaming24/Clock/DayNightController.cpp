// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayNightController.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Data/StreamTuningData.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogDayNightController, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogDayNightController, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//해는 지평선 아래에서 뜨고 져서 여명과 황혼을 표현
	constexpr float LowestSunElevation = -4.f;

	//달은 지평선 위에서 나타나 교대 직후의 하늘이 검게 비지 않도록 함
	constexpr float LowestMoonElevation = 10.f;

	//해와 달이 교대할 때 라이트 방향이 튀어 보이지 않도록 밝기를 0까지 줄이는 각도
	constexpr float HandoverFade = 1.5f;
}

ADayNightController::ADayNightController()
{
	PrimaryActorTick.bCanEverTick = true;
	//해가 초당 0.25도만 움직여 매 프레임 갱신이 필요 없음
	PrimaryActorTick.TickInterval = 0.05f;

#if WITH_EDITORONLY_DATA
	bIsSpatiallyLoaded = false;
#endif
}

void ADayNightController::BeginPlay()
{
	Super::BeginPlay();

	if (!Sun || !SkyLight)
	{
		DEBUG_LOG(TEXT("태양 또는 스카이 라이트가 지정되지 않음: %s"), *GetNameSafe(this));
		SetActorTickEnabled(false);
		return;
	}

	ApplyTime();
}

void ADayNightController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ApplyTime();
}

void ADayNightController::ApplyTime()
{
	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	const UWeatherSubsystem* Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();

	if (!Clock || !Weather || !Sun || !SkyLight)
	{
		return;
	}

	const UStreamTuningData& Tuning = Clock->GetTuning();
	const float Hour = Clock->GetSmoothMinuteOfDay() / GameTime::MinutesPerHour;
	const bool bSunUp = Hour >= Tuning.SunriseHour && Hour < Tuning.SunsetHour;
	const float DayLength = Tuning.SunsetHour - Tuning.SunriseHour;
	const float ArcLength = bSunUp ? DayLength : 24.f - DayLength;
	const float ArcElapsed = bSunUp ? Hour - Tuning.SunriseHour : FMath::Fmod(Hour - Tuning.SunsetHour + 24.f, 24.f);
	const float Arc = FMath::Clamp(ArcElapsed / ArcLength, 0.f, 1.f);

	const FDayPhaseLook Look = Tuning.GetBlendedLook(Clock->GetPhaseWeights());
	const FWeatherLook WeatherLook = Tuning.Weather.GetBlendedLook(Weather->GetWeatherWeights());
	const FDayPhaseLook& LightLook = bSunUp ? Look : Tuning.NightLook;
	const float LightScale = bSunUp ? WeatherLook.LightScale : FMath::Max(WeatherLook.LightScale, Tuning.Weather.MinMoonLightScale);
	const float MaxElevation = bSunUp ? Tuning.MaxSunElevation : Tuning.MaxMoonElevation;
	const float LowestElevation = bSunUp ? LowestSunElevation : LowestMoonElevation;
	const float RiseFromLowest = FMath::Sin(Arc * UE_PI) * FMath::Max(MaxElevation - LowestElevation, 0.f);
	const float Elevation = LowestElevation + RiseFromLowest;
	const float Fade = FMath::SmoothStep(0.f, HandoverFade, RiseFromLowest);

	//라이트는 천체의 반대 방향으로 비춤
	Sun->SetActorRotation(FRotator(-Elevation, Tuning.SunriseAzimuth + Arc * 180.f + 180.f, 0.f));
	Sun->GetComponent()->SetLightColor(LightLook.LightColor);
	Sun->GetComponent()->SetIntensity(LightLook.LightIntensity * LightScale * Fade);
	SkyLight->GetLightComponent()->SetIntensity(Look.SkyLightIntensity * WeatherLook.SkyLightScale);

	if (Fog)
	{
		Fog->GetComponent()->SetFogDensity(Look.FogDensity + WeatherLook.AddedFogDensity);
		Fog->GetComponent()->SetSkyAtmosphereAmbientContributionColorScale(WeatherLook.FogTint);
	}
}
