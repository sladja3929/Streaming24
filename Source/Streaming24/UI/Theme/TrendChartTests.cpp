// Fill out your copyright notice in the Description page of Project Settings.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/Theme/TrendChart.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogTrendChartTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogTrendChartTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	constexpr EAutomationTestFlags AxisTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrendChartAxisTest, "Streaming24.TrendChart.Axis", AxisTestFlags)

bool FTrendChartAxisTest::RunTest(const FString& Parameters)
{
	using namespace TrendChartAxis;

	const auto TestAxis = [this](const TCHAR* What, const FAxis& Axis, double Min, double Max, double Step)
	{
		TestEqual(FString::Printf(TEXT("%s: 아래"), What), Axis.Min, Min, 0.0001);
		TestEqual(FString::Printf(TEXT("%s: 위"), What), Axis.Max, Max, 0.0001);
		TestEqual(FString::Printf(TEXT("%s: 눈금"), What), Axis.Step, Step, 0.0001);
	};

	TestAxis(TEXT("막대는 0부터"), Make(40.0, 55.0, true, 0.01), 0.0, 60.0, 20.0);
	TestAxis(TEXT("크게 바뀐 선은 0부터"), Make(10.0, 150.0, false, 1.0), 0.0, 150.0, 50.0);
	TestAxis(TEXT("조금 바뀐 선은 그 둘레만"), Make(900.0, 1000.0, false, 1.0), 900.0, 1000.0, 50.0);
	TestAxis(TEXT("모두 0이어도 축이 있음"), Make(0.0, 0.0, false, 1.0), 0.0, 1.0, 1.0);
	TestAxis(TEXT("사람 수는 한 명보다 잘게 나누지 않음"), Make(0.0, 2.0, false, 1.0), 0.0, 2.0, 1.0);

	TestAxis(TEXT("그대로면 가운데에 놓음"), Make(200.0, 200.0, false, 1.0), 195.0, 205.0, 5.0);

	const FAxis Small = Make(1000.0, 1001.0, false, 1.0);
	TestTrue(TEXT("조금 바뀌었으면 확대하지 않음"), Small.Min <= 980.0 && Small.Max >= 1020.0);
	return true;
}

#endif
