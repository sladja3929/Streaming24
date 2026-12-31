// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayPhase.h"
#include "Data/StreamTuningData.h"
#include "Misc/AutomationTest.h"
#include "Sky/StreamSkyMath.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamSkyTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamSkyTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	//에셋 수치 조정에 영향받지 않도록 테스트 전용 값 사용
	const UStreamTuningData& MakeTuning()
	{
		UStreamTuningData* Tuning = NewObject<UStreamTuningData>();
		Tuning->SunriseHour = 6.f;
		Tuning->SunsetHour = 18.f;
		Tuning->DuskEndHour = 20.f;
		Tuning->SunriseAzimuth = 30.f;
		Tuning->MaxSunElevation = 60.f;
		Tuning->MaxMoonElevation = 45.f;
		return *Tuning;
	}

	constexpr int32 MinuteAt(int32 Day, int32 Hour, int32 Minute = 0)
	{
		return ((Day - 1) * 24 + Hour) * GameTime::MinutesPerHour + Minute;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSkyCurveHourTest, "Streaming24.Sky.CurveHour", TestFlags)

bool FStreamSkyCurveHourTest::RunTest(const FString& Parameters)
{
	const UStreamTuningData& Tuning = MakeTuning();
	TestEqual(TEXT("자정"), StreamSky::GetCurveHour(0.f, Tuning), 0.f, 0.001f);
	TestEqual(TEXT("일출은 곡선의 일출"), StreamSky::GetCurveHour(6.f, Tuning), 5.f, 0.001f);
	TestEqual(TEXT("일몰은 곡선의 일몰"), StreamSky::GetCurveHour(18.f, Tuning), 18.52f, 0.001f);
	TestEqual(TEXT("노을 끝은 곡선의 밤 시작"), StreamSky::GetCurveHour(20.f, Tuning), 22.f, 0.001f);

	float Previous = StreamSky::GetCurveHour(0.f, Tuning);

	for (int32 Minute = 1; Minute < GameTime::MinutesPerDay; ++Minute)
	{
		const float Current = StreamSky::GetCurveHour(static_cast<float>(Minute) / GameTime::MinutesPerHour, Tuning);

		if (Current <= Previous || Current - Previous > 0.05f)
		{
			AddError(FString::Printf(TEXT("%d분에서 곡선 시각이 끊김: %f -> %f"), Minute, Previous, Current));
			return false;
		}

		Previous = Current;
	}

	//노을 끝이 자정이거나 일몰과 같아도 범위를 벗어나지 않음
	UStreamTuningData* Edge = NewObject<UStreamTuningData>();
	Edge->SunsetHour = 20.f;
	Edge->DuskEndHour = 20.f;
	TestTrue(TEXT("노을 없음"), FMath::IsWithinInclusive(StreamSky::GetCurveHour(20.f, *Edge), 18.52f, 24.f));
	Edge->DuskEndHour = 24.f;
	TestTrue(TEXT("자정까지 노을"), FMath::IsWithinInclusive(StreamSky::GetCurveHour(23.99f, *Edge), 18.52f, 24.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSkyCelestialPoseTest, "Streaming24.Sky.CelestialPose", TestFlags)

bool FStreamSkyCelestialPoseTest::RunTest(const FString& Parameters)
{
	const UStreamTuningData& Tuning = MakeTuning();
	const FStreamCelestialPose Noon = StreamSky::GetCelestialPose(12.f, Tuning);
	TestTrue(TEXT("정오는 낮"), Noon.bSunUp);
	TestEqual(TEXT("정오의 해 고도"), Noon.BodyRotation.Pitch, 60.0, 0.01);
	TestEqual(TEXT("정오의 라이트 배율"), Noon.LightFade, 1.f, 0.001f);
	TestTrue(TEXT("라이트는 해의 반대로 비춤"), Noon.GetLightRotation().Vector().Equals(-Noon.SunDirection, 0.001));

	const FStreamCelestialPose Midnight = StreamSky::GetCelestialPose(0.f, Tuning);
	TestFalse(TEXT("자정은 밤"), Midnight.bSunUp);
	TestEqual(TEXT("자정의 달 고도"), Midnight.BodyRotation.Pitch, 45.0, 0.01);
	TestTrue(TEXT("자정의 해는 지평선 아래"), Midnight.SunDirection.Z < -0.5);

	TestEqual(TEXT("일출 순간의 라이트 배율"), StreamSky::GetCelestialPose(6.f, Tuning).LightFade, 0.f, 0.001f);
	TestEqual(TEXT("일몰 순간의 라이트 배율"), StreamSky::GetCelestialPose(18.f, Tuning).LightFade, 0.f, 0.001f);

	TestEqual(TEXT("일출 순간의 해 위치"), StreamSky::GetCelestialPose(6.f, Tuning).Arc, 0.f, 0.001f);
	TestEqual(TEXT("정오의 해 위치"), Noon.Arc, 0.5f, 0.001f);
	TestEqual(TEXT("일몰 순간의 달 위치"), StreamSky::GetCelestialPose(18.f, Tuning).Arc, 0.f, 0.001f);
	TestEqual(TEXT("자정의 달 위치"), Midnight.Arc, 0.5f, 0.001f);

	FVector Previous = StreamSky::GetCelestialPose(0.f, Tuning).SunDirection;

	for (int32 Minute = 1; Minute <= GameTime::MinutesPerDay; ++Minute)
	{
		const float Hour = static_cast<float>(Minute % GameTime::MinutesPerDay) / GameTime::MinutesPerHour;
		const FVector Current = StreamSky::GetCelestialPose(Hour, Tuning).SunDirection;

		if (FVector::DotProduct(Previous, Current) < 0.9998)
		{
			AddError(FString::Printf(TEXT("%d분에서 해 방향이 튐"), Minute));
			return false;
		}

		Previous = Current;
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSkyMoonPhaseTest, "Streaming24.Sky.MoonPhase", TestFlags)

bool FStreamSkyMoonPhaseTest::RunTest(const FString& Parameters)
{
	constexpr int32 CycleDays = 12;
	const float FirstNight = StreamSky::GetMoonPhase(MinuteAt(1, 20), CycleDays);
	TestEqual(TEXT("첫날 밤은 보름"), FirstNight, 0.5f, 0.001f);
	TestEqual(TEXT("자정이 지나도 같은 달"), StreamSky::GetMoonPhase(MinuteAt(2, 4), CycleDays), FirstNight, 0.001f);
	TestEqual(TEXT("정오 직전까지 같은 달"), StreamSky::GetMoonPhase(MinuteAt(2, 11, 59), CycleDays), FirstNight, 0.001f);
	TestEqual(TEXT("정오에 다음 위상"), StreamSky::GetMoonPhase(MinuteAt(2, 12), CycleDays), FirstNight + 1.f / CycleDays, 0.001f);
	TestEqual(TEXT("한 주기 뒤 다시 보름"), StreamSky::GetMoonPhase(MinuteAt(1 + CycleDays, 20), CycleDays), FirstNight, 0.001f);
	TestTrue(TEXT("첫날 정오 전도 범위 안"), FMath::IsWithin(StreamSky::GetMoonPhase(0, CycleDays), 0.f, 1.f));
	TestTrue(TEXT("주기가 0이어도 범위 안"), FMath::IsWithin(StreamSky::GetMoonPhase(MinuteAt(3, 0), 0), 0.f, 1.f));

	const double Later = MinuteAt(400, 3) + 0.5;
	TestTrue(TEXT("별 회전은 오래 지나도 스텝 사이에서 진행"), StreamSky::GetStarRotation(Later) > StreamSky::GetStarRotation(MinuteAt(400, 3)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStreamSkyWeatherBlendTest, "Streaming24.Sky.WeatherBlend", TestFlags)

bool FStreamSkyWeatherBlendTest::RunTest(const FString& Parameters)
{
	FWeatherTuning Tuning;
	Tuning.ClearLook.CloudCoverage = 0.2f;
	Tuning.ClearLook.Overcast = 0.f;
	Tuning.RainLook.CloudCoverage = 1.f;
	Tuning.RainLook.Overcast = 0.8f;

	FWeatherWeights Weights;
	Weights[EStreamWeather::Clear] = 0.75f;
	Weights[EStreamWeather::Rain] = 0.25f;
	const FWeatherLook Look = Tuning.GetBlendedLook(Weights);
	TestEqual(TEXT("구름량이 섞임"), Look.CloudCoverage, 0.4f, 0.001f);
	TestEqual(TEXT("흐린 정도가 섞임"), Look.Overcast, 0.2f, 0.001f);
	return true;
}

#endif
