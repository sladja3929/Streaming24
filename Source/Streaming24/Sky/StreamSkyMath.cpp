// Fill out your copyright notice in the Description page of Project Settings.

#include "Sky/StreamSkyMath.h"
#include "Clock/DayPhase.h"
#include "Data/StreamTuningData.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSkyMath, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSkyMath, Warning, Format, ##__VA_ARGS__)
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

	//하늘 색 곡선이 만들어진 기준 시각. 곡선 에셋을 바꾸면 함께 맞춤
	constexpr float CurveSunriseHour = 5.f;
	constexpr float CurveSunsetHour = 18.52f;
	constexpr float CurveDuskEndHour = 22.f;
	constexpr float HoursPerDay = 24.f;

	//별은 하루보다 조금 빨리 한 바퀴를 돌아 날마다 뜨는 시각이 당겨짐
	constexpr double SiderealDayMinutes = 1436.07;

	float MapHour(float Hour, float FromStart, float FromEnd, float ToStart, float ToEnd)
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(FromStart, FromEnd), FVector2f(ToStart, ToEnd), Hour);
	}
}

FStreamCelestialPose StreamSky::GetCelestialPose(float HourOfDay, const UStreamTuningData& Tuning)
{
	FStreamCelestialPose Pose;
	Pose.bSunUp = HourOfDay >= Tuning.SunriseHour && HourOfDay < Tuning.SunsetHour;

	const float DayLength = Tuning.SunsetHour - Tuning.SunriseHour;
	const float ArcLength = Pose.bSunUp ? DayLength : HoursPerDay - DayLength;
	const float ArcElapsed = Pose.bSunUp ? HourOfDay - Tuning.SunriseHour : FMath::Fmod(HourOfDay - Tuning.SunsetHour + HoursPerDay, HoursPerDay);
	const float Arc = FMath::Clamp(ArcElapsed / FMath::Max(ArcLength, UE_KINDA_SMALL_NUMBER), 0.f, 1.f);
	Pose.Arc = Arc;

	const float MaxElevation = Pose.bSunUp ? Tuning.MaxSunElevation : Tuning.MaxMoonElevation;
	const float LowestElevation = Pose.bSunUp ? LowestSunElevation : LowestMoonElevation;
	const float RiseFromLowest = FMath::Sin(Arc * UE_PI) * FMath::Max(MaxElevation - LowestElevation, 0.f);
	Pose.BodyRotation = FRotator(LowestElevation + RiseFromLowest, Tuning.SunriseAzimuth + Arc * 180.f, 0.f);
	Pose.LightFade = FMath::SmoothStep(0.f, HandoverFade, RiseFromLowest);

	if (Pose.bSunUp)
	{
		Pose.SunDirection = Pose.BodyRotation.Vector();
	}
	else
	{
		const float SunElevation = LowestSunElevation - FMath::Sin(Arc * UE_PI) * FMath::Max(Tuning.MaxSunElevation + LowestSunElevation, 0.f);
		Pose.SunDirection = FRotator(SunElevation, Tuning.SunriseAzimuth + 180.f + Arc * 180.f, 0.f).Vector();
	}

	return Pose;
}

float StreamSky::GetCurveHour(float HourOfDay, const UStreamTuningData& Tuning)
{
	if (HourOfDay < Tuning.SunriseHour)
	{
		return MapHour(HourOfDay, 0.f, Tuning.SunriseHour, 0.f, CurveSunriseHour);
	}

	if (HourOfDay < Tuning.SunsetHour)
	{
		return MapHour(HourOfDay, Tuning.SunriseHour, Tuning.SunsetHour, CurveSunriseHour, CurveSunsetHour);
	}

	if (HourOfDay < Tuning.DuskEndHour)
	{
		return MapHour(HourOfDay, Tuning.SunsetHour, Tuning.DuskEndHour, CurveSunsetHour, CurveDuskEndHour);
	}

	return MapHour(HourOfDay, Tuning.DuskEndHour, HoursPerDay, CurveDuskEndHour, HoursPerDay);
}

float StreamSky::GetMoonPhase(int32 TotalMinutes, int32 CycleDays)
{
	const int32 Cycle = FMath::Max(CycleDays, 1);
	const int32 Night = FMath::FloorToInt32((TotalMinutes - GameTime::MinutesPerDay / 2) / static_cast<double>(GameTime::MinutesPerDay));

	//첫날 밤이 보름
	const int32 Step = ((Night % Cycle) + Cycle) % Cycle;
	return FMath::Frac(0.5f + static_cast<float>(Step) / Cycle);
}

float StreamSky::GetStarRotation(double TotalMinutes)
{
	return static_cast<float>(FMath::Frac(TotalMinutes / SiderealDayMinutes));
}
