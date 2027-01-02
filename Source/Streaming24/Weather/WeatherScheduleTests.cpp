// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayPhase.h"
#include "Misc/AutomationTest.h"
#include "Weather/ForecastSummary.h"
#include "Weather/WeatherSchedule.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherScheduleTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherScheduleTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	//에셋 수치 조정에 영향받지 않도록 테스트 전용 값 사용
	struct FScheduleFixture
	{
		FWeatherTuning Tuning;
		FDayPhaseSchedule PhaseSchedule;

		FScheduleFixture()
		{
			Tuning.BlockHours = 4;
			Tuning.BlendMinutes = 30.f;
			Tuning.SeasonLengthDays = 2;
			Tuning.FirstSeason = EStreamSeason::Autumn;
			Tuning.MorningFogMultiplier = 1.f;
			Tuning.Spring = { 25.f, 25.f, 25.f, 0.f, 25.f };
			Tuning.Summer = { 0.f, 0.f, 1.f, 0.f, 0.f };
			Tuning.Autumn = { 50.f, 50.f, 0.f, 0.f, 0.f };
			Tuning.Winter = { 0.f, 0.f, 0.f, 1.f, 0.f };
			Tuning.WetHours = 1.f;
			Tuning.DryHours = 2.f;
			Tuning.SnowCoverHours = 4.f;
			Tuning.SnowMeltHours = 8.f;
		}

		FWeatherSchedule Make(int32 Seed) const { return FWeatherSchedule{ Tuning, PhaseSchedule, Seed }; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherForecastTest, "Streaming24.Weather.ForecastMatchesActual", TestFlags)

bool FWeatherForecastTest::RunTest(const FString& Parameters)
{
	const FScheduleFixture Fixture;
	const FWeatherSchedule Schedule = Fixture.Make(1234);
	const int32 Now = 13 * GameTime::MinutesPerHour + 20;
	const int32 Until = Now + 20 * GameTime::MinutesPerDay;
	const TArray<FWeatherPeriod> Periods = Schedule.GetPeriods(Now, Until);

	if (!TestTrue(TEXT("예보 있음"), Periods.Num() > 1))
	{
		return false;
	}

	TestTrue(TEXT("진행 중인 기후부터 시작"), Periods[0].StartMinutes <= Now && Periods[0].EndMinutes > Now);
	TestTrue(TEXT("요청한 시각까지 포함"), Periods.Last().EndMinutes >= Until);

	for (int32 Index = 0; Index < Periods.Num(); ++Index)
	{
		const FWeatherPeriod& Period = Periods[Index];
		bool bMatches = true;

		for (int32 Minutes = Period.StartMinutes; Minutes < Period.EndMinutes; ++Minutes)
		{
			bMatches &= Schedule.GetWeather(Minutes) == Period.Weather;
		}

		TestTrue(FString::Printf(TEXT("예보 %d번과 실제 기후 일치"), Index), bMatches);

		if (Index > 0)
		{
			TestEqual(TEXT("기간이 이어짐"), Period.StartMinutes, Periods[Index - 1].EndMinutes);
			TestTrue(TEXT("같은 기후는 하나로 묶임"), Period.Weather != Periods[Index - 1].Weather);
		}
	}

	int32 Differences = 0;
	const FWeatherSchedule Other = Fixture.Make(1235);

	for (int32 Minutes = 0; Minutes < Until; Minutes += 4 * GameTime::MinutesPerHour)
	{
		Differences += Schedule.GetWeather(Minutes) != Other.GetWeather(Minutes) ? 1 : 0;
	}

	TestTrue(TEXT("시드가 다르면 일정이 다름"), Differences > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherOverrideTest, "Streaming24.Weather.Override", TestFlags)

bool FWeatherOverrideTest::RunTest(const FString& Parameters)
{
	const FScheduleFixture Fixture;
	const FWeatherSchedule Plain = Fixture.Make(1234);
	FWeatherSchedule Schedule = Fixture.Make(1234);

	//추첨 단위의 경계와 어긋난 구간
	const int32 RainStart = 9 * GameTime::MinutesPerHour + 25;
	const int32 RainEnd = RainStart + 180;
	const int32 ClearEnd = 20 * GameTime::MinutesPerHour;
	const TArray<FWeatherPeriod> Overrides = { { EStreamWeather::Clear, 0, ClearEnd }, { EStreamWeather::Rain, RainStart, RainEnd } };
	Schedule.Overrides = Overrides;

	TestTrue(TEXT("비 전에는 맑음"), Schedule.GetWeather(RainStart - 1) == EStreamWeather::Clear);
	TestTrue(TEXT("뒤의 구간이 우선"), Schedule.GetWeather(RainStart) == EStreamWeather::Rain && Schedule.GetWeather(RainEnd - 1) == EStreamWeather::Rain);
	TestTrue(TEXT("끝은 포함하지 않음"), Schedule.GetWeather(RainEnd) == EStreamWeather::Clear);

	bool bSameAfter = true;

	for (int32 Minutes = ClearEnd; Minutes < 6 * GameTime::MinutesPerDay; ++Minutes)
	{
		bSameAfter &= Schedule.GetWeather(Minutes) == Plain.GetWeather(Minutes);
	}

	TestTrue(TEXT("구간 뒤는 원래 일정"), bSameAfter);

	const TArray<FWeatherPeriod> Periods = Schedule.GetPeriods(8 * GameTime::MinutesPerHour, 2 * GameTime::MinutesPerDay);

	if (TestTrue(TEXT("예보 구간 수"), Periods.Num() >= 3))
	{
		TestTrue(TEXT("예보의 비"), Periods[0].Weather == EStreamWeather::Clear && Periods[1].Weather == EStreamWeather::Rain && Periods[1].StartMinutes == RainStart && Periods[1].EndMinutes == RainEnd);

		bool bMatches = true;

		for (const FWeatherPeriod& Period : Periods)
		{
			for (int32 Minutes = Period.StartMinutes; Minutes < Period.EndMinutes; ++Minutes)
			{
				bMatches &= Schedule.GetWeather(Minutes) == Period.Weather;
			}
		}

		TestTrue(TEXT("예보와 실제 일치"), bMatches);
	}

	TestTrue(TEXT("바뀌는 순간에는 직전 기후"), Schedule.GetWeights(RainStart)[EStreamWeather::Clear] > 0.99f);
	TestTrue(TEXT("섞임이 끝난 뒤의 비"), Schedule.GetWeights(RainStart + 60.0)[EStreamWeather::Rain] > 0.99f);

	const TArray<FWeatherPeriod> Endless = { { EStreamWeather::Clear, 0, MAX_int32 } };
	Schedule.Overrides = Endless;
	const TArray<FWeatherPeriod> EndlessPeriods = Schedule.GetPeriods(480, 480 + 2 * GameTime::MinutesPerDay);
	TestTrue(TEXT("끝없는 구간"), EndlessPeriods.Num() == 1 && EndlessPeriods[0].EndMinutes >= 480 + 2 * GameTime::MinutesPerDay);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherSeasonTest, "Streaming24.Weather.Season", TestFlags)

bool FWeatherSeasonTest::RunTest(const FString& Parameters)
{
	const FScheduleFixture Fixture;
	FWeatherSchedule Schedule = Fixture.Make(77);
	const auto Day = [](int32 Index) { return Index * GameTime::MinutesPerDay; };

	TestTrue(TEXT("1일차 계절"), Schedule.GetSeason(0) == EStreamSeason::Autumn);
	TestTrue(TEXT("2일차 끝까지 유지"), Schedule.GetSeason(Day(2) - 1) == EStreamSeason::Autumn);
	TestTrue(TEXT("3일차 자정에 바뀜"), Schedule.GetSeason(Day(2)) == EStreamSeason::Winter);
	TestTrue(TEXT("겨울 다음은 봄"), Schedule.GetSeason(Day(4)) == EStreamSeason::Spring);
	TestTrue(TEXT("한 해가 지나면 반복"), Schedule.GetSeason(Day(8)) == EStreamSeason::Autumn);
	TestTrue(TEXT("겨울 확률표 사용"), Schedule.GetWeather(Day(2)) == EStreamWeather::Snow && Schedule.GetWeather(Day(4) - 1) == EStreamWeather::Snow);

	//확률이 같은 네 기후가 고르게 나오는지 확인
	TStaticArray<int32, StreamWeather::WeatherCount> Counts{ InPlace, 0 };
	constexpr int32 Samples = 4000;

	for (int32 Seed = 0; Seed < Samples; ++Seed)
	{
		++Counts[static_cast<int32>(Fixture.Make(Seed).GetWeather(Day(4)))];
	}

	TestEqual(TEXT("확률 0인 기후는 나오지 않음"), Counts[static_cast<int32>(EStreamWeather::Snow)], 0);
	TestEqual(TEXT("맑음 비율"), Counts[static_cast<int32>(EStreamWeather::Clear)] / static_cast<float>(Samples), 0.25f, 0.04f);
	TestEqual(TEXT("안개 비율"), Counts[static_cast<int32>(EStreamWeather::Fog)] / static_cast<float>(Samples), 0.25f, 0.04f);

	Schedule.ForcedSeason = EStreamSeason::Summer;
	TestTrue(TEXT("강제한 계절의 확률표 사용"), Schedule.GetWeather(0) == EStreamWeather::Rain);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherBlendTest, "Streaming24.Weather.Blend", TestFlags)

bool FWeatherBlendTest::RunTest(const FString& Parameters)
{
	const FScheduleFixture Fixture;
	const FWeatherSchedule Schedule = Fixture.Make(77);
	//가을 마지막 구간에서 겨울(눈)로 넘어가는 자정
	const int32 Change = 2 * GameTime::MinutesPerDay;
	const EStreamWeather Before = Schedule.GetWeather(Change - 1);

	TestEqual(TEXT("바뀌는 순간은 직전 기후"), Schedule.GetWeights(Change)[Before], 1.f);
	TestEqual(TEXT("중간은 절반씩"), Schedule.GetWeights(Change + 15.0)[EStreamWeather::Snow], 0.5f, 0.001f);
	TestEqual(TEXT("보간이 끝나면 새 기후만"), Schedule.GetWeights(Change + 30.0)[EStreamWeather::Snow], 1.f);

	for (double Minutes = 0.0; Minutes < 2.0 * Change; Minutes += 7.3)
	{
		const FWeatherWeights Weights = Schedule.GetWeights(Minutes);
		float Total = 0.f;

		for (const float Value : Weights.Values)
		{
			Total += Value;
		}

		if (!FMath::IsNearlyEqual(Total, 1.f, 0.001f))
		{
			AddError(FString::Printf(TEXT("%.1f분의 비중 합이 1이 아님: %f"), Minutes, Total));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherSurfaceTest, "Streaming24.Weather.Surface", TestFlags)

bool FWeatherSurfaceTest::RunTest(const FString& Parameters)
{
	const FScheduleFixture Fixture;
	FWeatherSurface Surface;
	Surface.Advance(EStreamWeather::Rain, Fixture.Tuning, 30.f);
	TestEqual(TEXT("비 30분"), Surface.Wetness, 0.5f, 0.001f);
	Surface.Advance(EStreamWeather::Rain, Fixture.Tuning, 600.f);
	TestEqual(TEXT("완전히 젖은 뒤 유지"), Surface.Wetness, 1.f);
	Surface.Advance(EStreamWeather::Clear, Fixture.Tuning, 60.f);
	TestEqual(TEXT("그친 뒤 1시간"), Surface.Wetness, 0.5f, 0.001f);
	Surface.Advance(EStreamWeather::Snow, Fixture.Tuning, 120.f);
	TestEqual(TEXT("눈 2시간"), Surface.SnowCover, 0.5f, 0.001f);
	TestEqual(TEXT("눈이 오는 동안 마름"), Surface.Wetness, 0.f);

	//로드할 때의 복원이 1분씩 진행한 결과와 같은지 확인
	const FWeatherSchedule Schedule = Fixture.Make(4321);
	const int32 Until = 5 * GameTime::MinutesPerDay + 777;
	FWeatherSurface Stepped;

	for (int32 Minutes = 0; Minutes < Until; ++Minutes)
	{
		Stepped.Advance(Schedule.GetWeather(Minutes), Fixture.Tuning, 1.f);
	}

	const FWeatherSurface Restored = Schedule.CalculateSurface(Until);
	TestEqual(TEXT("젖음 복원"), Restored.Wetness, Stepped.Wetness, 0.01f);
	TestEqual(TEXT("눈 덮임 복원"), Restored.SnowCover, Stepped.SnowCover, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FForecastSummaryTest, "Streaming24.Weather.ForecastSummary", TestFlags)

bool FForecastSummaryTest::RunTest(const FString& Parameters)
{
	const TArray<FWeatherPeriod> Periods = {
		{ EStreamWeather::Clear, 100, 240 },
		{ EStreamWeather::Cloudy, 240, 480 },
		{ EStreamWeather::Rain, 480, 720 },
		{ EStreamWeather::Snow, 720, 960 }
	};

	TestTrue(TEXT("진행 중인 칸은 남은 시간의 기후"), ForecastSummary::GetSlotWeather(Periods, 100, 0, 240) == EStreamWeather::Clear);
	TestTrue(TEXT("한 칸에 섞여 있으면 비를 먼저 표시"), ForecastSummary::GetSlotWeather(Periods, 100, 240, 600) == EStreamWeather::Rain);
	TestTrue(TEXT("비와 눈이 섞이면 먼저 오는 것"), ForecastSummary::GetSlotWeather(Periods, 100, 600, 960) == EStreamWeather::Rain);
	TestFalse(TEXT("지난 칸은 비어 있음"), ForecastSummary::GetSlotWeather(Periods, 300, 0, 240).IsSet());
	TestFalse(TEXT("예보 밖은 비어 있음"), ForecastSummary::GetSlotWeather(Periods, 100, 960, 1200).IsSet());

	const TOptional<FWetSpell> Rain = ForecastSummary::FindWetSpell(Periods, 100);

	if (TestTrue(TEXT("비 소식 있음"), Rain.IsSet()))
	{
		TestTrue(TEXT("가장 먼저 오는 비"), Rain->Weather == EStreamWeather::Rain);
		TestEqual(TEXT("비가 시작하는 시각"), Rain->StartMinutes, 480);
		TestTrue(TEXT("비가 그치는 시각"), Rain->EndMinutes == 720);
		TestTrue(TEXT("그치지 않고 눈으로 바뀜"), Rain->NextWet == EStreamWeather::Snow);
	}

	const TOptional<FWetSpell> Snow = ForecastSummary::FindWetSpell(Periods, 720);

	if (TestTrue(TEXT("눈 소식 있음"), Snow.IsSet()))
	{
		TestTrue(TEXT("지난 비는 제외"), Snow->Weather == EStreamWeather::Snow);
		TestFalse(TEXT("예보 끝까지 이어지면 그치는 시각을 모름"), Snow->EndMinutes.IsSet());
	}

	TestFalse(TEXT("비·눈이 없으면 비어 있음"), ForecastSummary::FindWetSpell(MakeArrayView(Periods.GetData(), 2), 100).IsSet());
	return true;
}

#endif
