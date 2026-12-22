// Fill out your copyright notice in the Description page of Project Settings.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Clock/GameClockSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamDebugCommands, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamDebugCommands, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace StreamDebugCommands
{
	template <typename SubsystemType>
	static SubsystemType* FindSubsystem(UWorld* World, FOutputDevice& Ar)
	{
		SubsystemType* Subsystem = World ? World->GetSubsystem<SubsystemType>() : nullptr;

		if (!Subsystem)
		{
			Ar.Log(TEXT("플레이 중에만 사용할 수 있음"));
		}

		return Subsystem;
	}

	//숫자가 아닌 입력을 0으로 처리하지 않도록 확인
	static bool ParseNumber(const TArray<FString>& Args, double& OutValue)
	{
		return Args.Num() == 1 && Args[0].IsNumeric() && LexTryParseString(OutValue, *Args[0]);
	}

	static void TimeScale(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>(World, Ar);
		double Scale = 0.0;

		if (!Clock)
		{
			return;
		}

		if (!ParseNumber(Args, Scale) || Scale < 0.0)
		{
			Ar.Log(TEXT("사용법: Stream.TimeScale <0 이상 배율>"));
			return;
		}

		Clock->SetTimeScale(static_cast<float>(Scale));
		Ar.Logf(TEXT("배속 x%g"), Clock->GetTimeScale());
	}

	static void SkipTo(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>(World, Ar);

		if (!Clock)
		{
			return;
		}

		FString HourText = Args.Num() == 1 ? Args[0] : FString();
		FString MinuteText = TEXT("0");
		HourText.Split(TEXT(":"), &HourText, &MinuteText);
		int32 Hour = 0;
		int32 Minute = 0;

		if (!LexTryParseString(Hour, *HourText) || !LexTryParseString(Minute, *MinuteText) || !FMath::IsWithin(Hour, 0, 24) || !FMath::IsWithin(Minute, 0, 60))
		{
			Ar.Log(TEXT("사용법: Stream.SkipTo <시:분> (예: 21:30)"));
			return;
		}

		//지난 시각이면 다음 날로 진행
		const int32 Target = Hour * GameTime::MinutesPerHour + Minute;
		Clock->AdvanceMinutes((Target - Clock->GetMinuteOfDay() + GameTime::MinutesPerDay) % GameTime::MinutesPerDay);
		Ar.Logf(TEXT("%d일차 %02d:%02d"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute());
	}

	static void PauseClock(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>(World, Ar))
		{
			Clock->SetClockPaused(!Clock->IsClockPaused());
			Ar.Log(Clock->IsClockPaused() ? TEXT("시계 정지") : TEXT("시계 재개"));
		}
	}

	static void AddMoney(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>(World, Ar);
		double Amount = 0.0;

		if (!Progress)
		{
			return;
		}

		if (!ParseNumber(Args, Amount))
		{
			Ar.Log(TEXT("사용법: Stream.AddMoney <금액>"));
			return;
		}

		Progress->AddMoney(Amount);
		Ar.Logf(TEXT("돈 %.0f"), Progress->GetMoney());
	}

	static void ForceWeather(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UWeatherSubsystem* Weather = FindSubsystem<UWeatherSubsystem>(World, Ar);

		if (!Weather)
		{
			return;
		}

		const FString Name = Args.Num() == 1 ? Args[0] : FString();

		if (Name.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
		{
			Weather->SetForcedWeather({});
			Ar.Log(TEXT("기후 강제 해제"));
			return;
		}

		const UEnum* WeatherEnum = StaticEnum<EStreamWeather>();

		//마지막 항목은 자동 생성되는 _MAX
		for (int32 Index = 0; Index < WeatherEnum->NumEnums() - 1; ++Index)
		{
			if (WeatherEnum->GetNameStringByIndex(Index).Equals(Name, ESearchCase::IgnoreCase))
			{
				Weather->SetForcedWeather(static_cast<EStreamWeather>(WeatherEnum->GetValueByIndex(Index)));
				Ar.Logf(TEXT("기후 강제: %s"), *WeatherEnum->GetNameStringByIndex(Index));
				return;
			}
		}

		Ar.Log(TEXT("사용법: Stream.Weather <Clear|Cloudy|Rain|Snow|Fog|Auto>"));
	}

	static void Save(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>(World, Ar))
		{
			Ar.Log(Progress->SaveProgress() ? TEXT("저장 완료") : TEXT("저장 실패"));
		}
	}

	static void Load(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>(World, Ar))
		{
			Ar.Log(Progress->LoadProgress() ? TEXT("로드 완료") : TEXT("로드 실패"));
		}
	}

	using FCommandDelegate = FConsoleCommandWithWorldArgsAndOutputDeviceDelegate;

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice TimeScaleCommand(TEXT("Stream.TimeScale"), TEXT("시간 배속 변경: <배율>"), FCommandDelegate::CreateStatic(&TimeScale));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SkipToCommand(TEXT("Stream.SkipTo"), TEXT("다음 해당 시각까지 시뮬레이션하며 이동: <시:분>"), FCommandDelegate::CreateStatic(&SkipTo));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice PauseCommand(TEXT("Stream.PauseClock"), TEXT("시계 정지·재개"), FCommandDelegate::CreateStatic(&PauseClock));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice AddMoneyCommand(TEXT("Stream.AddMoney"), TEXT("돈 추가: <금액>"), FCommandDelegate::CreateStatic(&AddMoney));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice WeatherCommand(TEXT("Stream.Weather"), TEXT("기후 강제: <Clear|Cloudy|Rain|Snow|Fog|Auto>"), FCommandDelegate::CreateStatic(&ForceWeather));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SaveCommand(TEXT("Stream.Save"), TEXT("진행 저장"), FCommandDelegate::CreateStatic(&Save));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice LoadCommand(TEXT("Stream.Load"), TEXT("진행 로드"), FCommandDelegate::CreateStatic(&Load));
}
#endif
