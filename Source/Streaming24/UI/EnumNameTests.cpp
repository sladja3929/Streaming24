// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"
#include "Progress/ChannelState.h"
#include "Weather/StreamWeather.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogEnumNameTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogEnumNameTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

//에디터는 UMETA 이름을, 패키지 빌드는 UENUM에 연결한 함수를 쓰므로 연결과 이름이 같은지 확인
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnumNameTest, "Streaming24.UI.EnumNames", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEnumNameTest::RunTest(const FString& Parameters)
{
	const auto Check = [this](const UEnum* Enum, const TCHAR* FunctionName, FText (*GetName)(int32))
	{
		TestEqual(Enum->GetName() + TEXT(" 이름 함수 연결"), Enum->GetMetaData(TEXT("EnumDisplayNameFn")), FString(FunctionName));

		//마지막 항목은 UHT가 붙이는 _MAX
		const int32 Count = Enum->NumEnums() - 1;

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FString Expected = Enum->GetMetaData(TEXT("DisplayName"), Index);
			TestFalse(Enum->GetNameStringByIndex(Index) + TEXT(" 표시 이름 있음"), Expected.IsEmpty());
			TestEqual(Enum->GetNameStringByIndex(Index), GetName(Index).ToString(), Expected);
		}
	};

	Check(StaticEnum<EStreamWeather>(), TEXT("StreamWeather::GetWeatherName"), &StreamWeather::GetWeatherName);
	Check(StaticEnum<EStreamSeason>(), TEXT("StreamWeather::GetSeasonName"), &StreamWeather::GetSeasonName);
	Check(StaticEnum<EBroadcastState>(), TEXT("ChannelState::GetBroadcastStateName"), &ChannelState::GetBroadcastStateName);
	return true;
}

#endif
