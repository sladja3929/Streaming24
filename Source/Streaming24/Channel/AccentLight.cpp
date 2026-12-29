//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/AccentLight.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogAccentLight, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogAccentLight, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//1초에 지나가는 노이즈 칸 수
	constexpr double FlickerSpeed = 3.1;

	//PerlinNoise1D가 되풀이되는 길이
	constexpr double NoisePeriod = 256.0;

	//작은 불빛이라 이 거리 밖에서는 그리지 않고, 그 앞에서 서서히 줄임
	constexpr float MaxLightDistance = 2500.f;
	constexpr float LightFadeRange = 500.f;
}

void FAccentLight::InitLight(UPointLightComponent& Light)
{
	//모닥불 불빛과 같은 단위와 감쇠
	Light.bUseInverseSquaredFalloff = false;
	Light.LightFalloffExponent = 2.2f;
	Light.Intensity = 0.f;
	Light.SourceRadius = 1.f;
	Light.SoftSourceRadius = 4.f;
	Light.CastShadows = false;
	Light.MaxDrawDistance = MaxLightDistance;
	Light.MaxDistanceFadeRange = LightFadeRange;
}

void FAccentLight::ApplyTo(UPointLightComponent& Light) const
{
	Light.SetVisibility(Intensity > 0.f);
	Light.SetRelativeLocation(Location);
	Light.SetLightColor(Color);
	Light.SetAttenuationRadius(Radius);
}

float FAccentLight::GetLevel(const UWorld* World, double Time) const
{
	const UGameClockSubsystem* Clock = World ? World->GetSubsystem<UGameClockSubsystem>() : nullptr;
	const float Phase = Clock ? PhaseScale.Blend(Clock->GetPhaseWeights()) : 1.f;
	//오래 켜 둬도 float 정밀도가 떨어지지 않게 double로 접은 뒤 바꿈
	const float NoiseTime = static_cast<float>(FMath::Fmod(Time * FlickerSpeed, NoisePeriod));
	return Phase * (1.f + Flicker * FMath::PerlinNoise1D(NoiseTime));
}
