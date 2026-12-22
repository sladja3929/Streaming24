// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayPhase.h"
#include "Misc/AutomationTest.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogDayPhaseTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogDayPhaseTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDayPhaseScheduleTest, "Streaming24.Clock.DayPhaseSchedule", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDayPhaseScheduleTest::RunTest(const FString& Parameters)
{
	const FDayPhaseSchedule Schedule;
	const auto TestPhase = [this, &Schedule](float Hour, EDayPhase Expected)
	{
		TestEqual(FString::Printf(TEXT("%.2f시 구간"), Hour), static_cast<int32>(Schedule.GetPhase(Hour * 60.f)), static_cast<int32>(Expected));
	};

	TestPhase(0.f, EDayPhase::Night);
	TestPhase(4.99f, EDayPhase::Night);
	TestPhase(5.f, EDayPhase::Morning);
	TestPhase(10.f, EDayPhase::Day);
	TestPhase(17.f, EDayPhase::Evening);
	TestPhase(21.f, EDayPhase::Night);
	TestPhase(23.99f, EDayPhase::Night);

	//경계 정각은 반반, 보간 범위 밖은 한 구간
	TestEqual(TEXT("17시 저녁 비중"), Schedule.GetWeights(17.f * 60.f)[EDayPhase::Evening], 0.5f, 0.001f);
	TestEqual(TEXT("17시 낮 비중"), Schedule.GetWeights(17.f * 60.f)[EDayPhase::Day], 0.5f, 0.001f);
	TestEqual(TEXT("5시 밤 비중"), Schedule.GetWeights(5.f * 60.f)[EDayPhase::Night], 0.5f, 0.001f);
	TestEqual(TEXT("13시 낮 비중"), Schedule.GetWeights(13.f * 60.f)[EDayPhase::Day], 1.f, 0.001f);

	//자정에 경계를 두어도 양쪽에서 이어지는지 확인
	FDayPhaseSchedule MidnightSchedule;
	MidnightSchedule.MorningStartHour = 0.f;
	TestEqual(TEXT("자정 직전 아침 비중"), MidnightSchedule.GetWeights(1425.f)[EDayPhase::Morning], 0.25f, 0.001f);
	TestEqual(TEXT("자정 직후 아침 비중"), MidnightSchedule.GetWeights(15.f)[EDayPhase::Morning], 0.75f, 0.001f);

	TestTrue(TEXT("기본 구간표 유효"), Schedule.IsValid());
	FDayPhaseSchedule WrongOrder;
	WrongOrder.NightStartHour = 1.f;
	TestFalse(TEXT("자정을 넘긴 밤 시작은 무효"), WrongOrder.IsValid());
	FDayPhaseSchedule TooShort;
	TooShort.DayStartHour = 5.5f;
	TestFalse(TEXT("보간 시간보다 짧은 구간은 무효"), TooShort.IsValid());

	//하루 전체에서 합이 1이고 분 사이에 계단이 없는지 확인
	for (int32 Minute = 0; Minute < GameTime::MinutesPerDay; ++Minute)
	{
		const FDayPhaseWeights Now = Schedule.GetWeights(Minute);
		const FDayPhaseWeights Next = Schedule.GetWeights((Minute + 1) % GameTime::MinutesPerDay);
		float Sum = 0.f;
		float MaxChange = 0.f;

		for (int32 Index = 0; Index < static_cast<int32>(EDayPhase::Count); ++Index)
		{
			const EDayPhase Phase = static_cast<EDayPhase>(Index);
			Sum += Now[Phase];
			MaxChange = FMath::Max(MaxChange, FMath::Abs(Next[Phase] - Now[Phase]));
		}

		if (!FMath::IsNearlyEqual(Sum, 1.f, 0.001f) || MaxChange > 1.f / Schedule.BlendMinutes + 0.001f)
		{
			AddError(FString::Printf(TEXT("%d분: 합 %.3f, 최대 변화 %.3f"), Minute, Sum, MaxChange));
		}
	}

	return true;
}

#endif
