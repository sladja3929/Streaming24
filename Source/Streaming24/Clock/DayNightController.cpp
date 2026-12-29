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
#include "HAL/IConsoleManager.h"
#include "Sky/StreamSkyDome.h"
#include "Sky/StreamSkyMath.h"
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
	//라이트가 조금이라도 돌면 그 라이트의 그림자맵 전체를 다시 그림. 이 각도만큼 모아서 돌려 다시 그리는 횟수를 줄임
	//낮게 뜬 빛은 같은 각도에도 땅의 그림자가 훨씬 멀리 움직이므로 고도의 사인을 곱해 줄임
	//0.05도면 배속 1에서 한낮에는 초당 4~5번, 고도 약 15도 아래에서는 갱신마다 돌림
	TAutoConsoleVariable<float> CVarSunStepDegrees(
		TEXT("Stream.SunStepDegrees"),
		0.05f,
		TEXT("빛이 머리 위에 있을 때 해·달 라이트를 한 번에 돌리는 최소 각도(도). 고도가 낮을수록 줄고, 0이면 갱신 때마다 돌림"));
}

ADayNightController::ADayNightController()
{
	PrimaryActorTick.bCanEverTick = true;
	//해·달·별이 초당 0.25도만 움직여 매 프레임 갱신이 필요 없음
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

	if (!SkyDome)
	{
		DEBUG_LOG(TEXT("하늘 돔이 지정되지 않아 하늘이 시각을 따르지 않음: %s"), *GetNameSafe(this));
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
	const FStreamCelestialPose Pose = StreamSky::GetCelestialPose(Clock->GetSmoothMinuteOfDay() / GameTime::MinutesPerHour, Tuning);

	const FDayPhaseLook Look = Tuning.GetBlendedLook(Clock->GetPhaseWeights());
	const FWeatherLook WeatherLook = Tuning.Weather.GetBlendedLook(Weather->GetWeatherWeights());
	const FDayPhaseLook& LightLook = Pose.bSunUp ? Look : Tuning.NightLook;
	const float LightScale = Pose.bSunUp ? WeatherLook.LightScale : FMath::Max(WeatherLook.LightScale, Tuning.Weather.MinMoonLightScale);

	const FQuat LightRotation = Pose.GetLightRotation().Quaternion();
	const double Turned = FMath::RadiansToDegrees(Sun->GetActorQuat().AngularDistance(LightRotation));
	const double MinTurn = CVarSunStepDegrees.GetValueOnGameThread() * FMath::Abs(LightRotation.GetForwardVector().Z);

	if (Turned > 0.0 && Turned >= MinTurn)
	{
		Sun->SetActorRotation(LightRotation);
	}

	Sun->GetComponent()->SetLightColor(LightLook.LightColor);
	Sun->GetComponent()->SetIntensity(LightLook.LightIntensity * LightScale * Pose.LightFade);
	SkyLight->GetLightComponent()->SetIntensity(Look.SkyLightIntensity * WeatherLook.SkyLightScale);

	if (Fog)
	{
		Fog->GetComponent()->SetFogDensity(Look.FogDensity + WeatherLook.AddedFogDensity);
		Fog->GetComponent()->SetSkyAtmosphereAmbientContributionColorScale(WeatherLook.FogTint);
	}

	if (SkyDome)
	{
		SkyDome->ApplySky(Clock->GetSmoothTotalMinutes(), Pose, WeatherLook, Tuning);
	}
}
