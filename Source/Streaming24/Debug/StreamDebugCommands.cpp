// Fill out your copyright notice in the Description page of Project Settings.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/Campfire/CampfireStation.h"
#include "Channel/ChannelStation.h"
#include "Channel/Record/RecordStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"
#include "Sleep/SleepSubsystem.h"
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
		const UGameClockSubsystem* Clock = FindSubsystem<UGameClockSubsystem>(World, Ar);
		USleepSubsystem* Sleep = Clock ? FindSubsystem<USleepSubsystem>(World, Ar) : nullptr;

		if (!Clock || !Sleep)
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

		if (!Sleep->SkipMinutes((Target - Clock->GetMinuteOfDay() + GameTime::MinutesPerDay) % GameTime::MinutesPerDay))
		{
			Ar.Log(TEXT("자는 중에는 시각을 옮길 수 없음"));
			return;
		}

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
		Ar.Logf(TEXT("돈 %.2f"), Progress->GetMoney());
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

	static void ForceSeason(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UWeatherSubsystem* Weather = FindSubsystem<UWeatherSubsystem>(World, Ar);

		if (!Weather)
		{
			return;
		}

		const FString Name = Args.Num() == 1 ? Args[0] : FString();

		if (Name.Equals(TEXT("Auto"), ESearchCase::IgnoreCase))
		{
			Weather->SetForcedSeason({});
			Ar.Log(TEXT("계절 강제 해제"));
			return;
		}

		const UEnum* SeasonEnum = StaticEnum<EStreamSeason>();

		//마지막 항목은 자동 생성되는 _MAX
		for (int32 Index = 0; Index < SeasonEnum->NumEnums() - 1; ++Index)
		{
			if (SeasonEnum->GetNameStringByIndex(Index).Equals(Name, ESearchCase::IgnoreCase))
			{
				Weather->SetForcedSeason(static_cast<EStreamSeason>(SeasonEnum->GetValueByIndex(Index)));
				Ar.Logf(TEXT("계절 강제: %s"), *SeasonEnum->GetNameStringByIndex(Index));
				return;
			}
		}

		Ar.Log(TEXT("사용법: Stream.Season <Spring|Summer|Autumn|Winter|Auto>"));
	}

	static void Refill(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>(World, Ar);
		double Percent = 100.0;

		if (!Simulation)
		{
			return;
		}

		if (Args.IsEmpty() || Args.Num() > 2 || (Args.Num() == 2 && !LexTryParseString(Percent, *Args[1])))
		{
			Ar.Log(TEXT("사용법: Stream.Refill <채널 ID> [퍼센트]"));
			return;
		}

		AChannelStation* Station = Simulation->FindStation(FName(*Args[0]));

		if (!Station)
		{
			Ar.Logf(TEXT("채널을 찾을 수 없음: %s"), *Args[0]);
			return;
		}

		Ar.Log(Station->Refill(0, static_cast<float>(Percent / 100.0)) ? TEXT("보충 완료") : TEXT("보충할 수 없음"));
	}

	static void Channel(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>(World, Ar);
		const UBroadcastSimSubsystem* Simulation = Progress ? FindSubsystem<UBroadcastSimSubsystem>(World, Ar) : nullptr;
		const AChannelStation* Station = Simulation && Args.Num() >= 2 ? Simulation->FindStation(FName(*Args[0])) : nullptr;
		FChannelState* State = Station ? Progress->FindChannel(Station->GetDefinition()->ChannelId) : nullptr;
		double Value = 0.0;
		bool bDone = false;

		if (Station && Args[1].Equals(TEXT("Close"), ESearchCase::IgnoreCase))
		{
			bDone = Progress->CloseChannel(Station->GetDefinition()->ChannelId);
		}
		else if (Station && Args[1].Equals(TEXT("Open"), ESearchCase::IgnoreCase))
		{
			const UChannelDefinition& Definition = *Station->GetDefinition();
			const UShopSubsystem* Shop = World->GetSubsystem<UShopSubsystem>();

			//방송 화면에서 다시 개설하거나 임무를 이어 갈 수 있도록 시작 장비까지 산 것으로 기록
			if (!Shop->HasChannelSet(Definition))
			{
				if (const UChannelShopItem* Set = Shop->FindChannelSet(Definition))
				{
					Progress->AddPurchase(Set->ItemId);
				}
			}

			bDone = Progress->OpenChannel(Definition);
		}
		else if (State && Args.Num() == 3 && LexTryParseString(Value, *Args[2]))
		{
			if (Args[1].Equals(TEXT("Freshness"), ESearchCase::IgnoreCase))
			{
				State->Freshness = FMath::Clamp(Value / 100.0, 0.0, 1.0);
				bDone = true;
			}
		}

		Ar.Log(bDone ? TEXT("완료") : TEXT("할 수 없음. 사용법: Stream.Channel <채널 ID> <Open|Close|Freshness 퍼센트>"));
	}

	static void Loan(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>(World, Ar);
		const UGameClockSubsystem* Clock = Progress ? FindSubsystem<UGameClockSubsystem>(World, Ar) : nullptr;
		const TArray<double>& Payments = UStreamTuningData::Get()->LoanPayments;

		if (!Clock || Args.Num() != 1 || Payments.IsEmpty())
		{
			Ar.Log(TEXT("사용법: Stream.Loan <Due|Overdue|Last>"));
			return;
		}

		//다 갚았거나 집을 잃은 뒤에도 다시 시험할 수 있도록 처음 상태에서 만듦
		FLoanState State;
		State.PassedPayments = FMath::Min(Progress->GetLoan().PassedPayments, Payments.Num() - 1);
		State.NextPaymentMinutes = (Clock->GetTotalMinutes() / GameTime::MinutesPerDay + 1) * GameTime::MinutesPerDay;

		if (Args[0].Equals(TEXT("Overdue"), ESearchCase::IgnoreCase))
		{
			State.PassedPayments = FMath::Max(State.PassedPayments, 1);
			State.Overdue = Payments[State.PassedPayments - 1];
		}
		else if (Args[0].Equals(TEXT("Last"), ESearchCase::IgnoreCase))
		{
			State.PassedPayments = Payments.Num() - 1;
		}

		if (Progress->GetMissions().bTutorial)
		{
			Ar.Log(TEXT("튜토리얼 중에는 상환하지 않고 정산할 때 상환일이 미뤄짐"));
		}

		Progress->SetLoan(State);
		const FLoanPayment Payment = Progress->GetNextPayment();
		Ar.Logf(TEXT("다음 상환: %d일차 0시 %.2f (연체 %.2f), 남은 횟수 %d"), Payment.TotalMinutes / GameTime::MinutesPerDay + 1, Payment.Amount, Payment.Overdue, Payment.RemainingCount);
	}

	static void RecordDeck(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>(World, Ar);
		ARecordStation* Station = Simulation && Args.Num() >= 2 ? Cast<ARecordStation>(Simulation->FindStation(FName(*Args[0]))) : nullptr;
		double Percent = 0.0;

		if (Station && Args[1].Equals(TEXT("Skip"), ESearchCase::IgnoreCase))
		{
			Station->DebugToggleSkip();
		}
		else if (Station && Args[1].Equals(TEXT("TurnOver"), ESearchCase::IgnoreCase))
		{
			Station->DebugTurnOver();
		}
		else if (Station && Args[1].Equals(TEXT("EndSide"), ESearchCase::IgnoreCase))
		{
			Station->DebugEndSide();
		}
		else if (Station && Args.Num() == 3 && Args[1].Equals(TEXT("Dust"), ESearchCase::IgnoreCase) && LexTryParseString(Percent, *Args[2]))
		{
			Station->DebugSetDust(static_cast<float>(Percent / 100.0));
		}
		else
		{
			Ar.Log(TEXT("사용법: Stream.RecordDeck <레코드판 채널 ID> <Skip|TurnOver|EndSide|Dust 퍼센트>"));
		}
	}

	static void CampfireFire(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>(World, Ar);
		ACampfireStation* Station = Simulation && Args.Num() >= 2 ? Cast<ACampfireStation>(Simulation->FindStation(FName(*Args[0]))) : nullptr;
		double Percent = 0.0;

		if (Station && Args[1].Equals(TEXT("Toggle"), ESearchCase::IgnoreCase))
		{
			Station->DebugToggleFire();
		}
		else if (Station && Args.Num() == 3 && Args[1].Equals(TEXT("Damp"), ESearchCase::IgnoreCase) && LexTryParseString(Percent, *Args[2]))
		{
			Station->DebugSetDampness(static_cast<float>(Percent / 100.0));
		}
		else
		{
			Ar.Log(TEXT("사용법: Stream.CampfireFire <모닥불 채널 ID> <Toggle|Damp 퍼센트>"));
		}
	}

	static void ForceClipEvent(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>(World, Ar);

		if (!Simulation)
		{
			return;
		}

		if (Args.IsEmpty() || Args.Num() > 2)
		{
			Ar.Log(TEXT("사용법: Stream.ClipEvent <채널 ID> [이벤트 ID]"));
			return;
		}

		const bool bStarted = Simulation->ForceClipEvent(FName(*Args[0]), Args.Num() == 2 ? FName(*Args[1]) : NAME_None);
		Ar.Log(bStarted ? TEXT("클립 이벤트 시작") : TEXT("개설된 채널이나 정의된 이벤트를 찾지 못함"));
	}

	static void SaveClip(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UBroadcastSimSubsystem* Simulation = FindSubsystem<UBroadcastSimSubsystem>(World, Ar);

		if (!Simulation)
		{
			return;
		}

		if (Args.Num() != 1)
		{
			Ar.Log(TEXT("사용법: Stream.Clip <채널 ID>"));
			return;
		}

		switch (Simulation->SaveClip(FName(*Args[0])))
		{
		case EClipResult::Saved:
			Ar.Log(TEXT("클립 저장"));
			break;
		case EClipResult::AlreadySaved:
			Ar.Log(TEXT("이미 저장한 이벤트"));
			break;
		case EClipResult::Offline:
			Ar.Log(TEXT("방송이 꺼져 있음"));
			break;
		default:
			Ar.Log(TEXT("진행 중인 이벤트 없음"));
			break;
		}
	}

	static void Buy(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		UShopSubsystem* Shop = FindSubsystem<UShopSubsystem>(World, Ar);

		if (!Shop)
		{
			return;
		}

		const UShopItemDefinition* Item = Args.Num() == 1 ? Shop->FindItem(FName(*Args[0])) : nullptr;

		if (!Item)
		{
			Ar.Log(TEXT("사용법: Stream.Buy <항목 ID>"));

			for (const UShopItemDefinition* Listed : Shop->GetItems())
			{
				if (Listed)
				{
					Ar.Logf(TEXT("  %s (%.0f)"), *Listed->ItemId.ToString(), Listed->Price);
				}
			}

			return;
		}

		Ar.Log(Shop->Purchase(*Item) == EPurchaseResult::Available ? TEXT("구매 완료") : TEXT("구매할 수 없음"));
	}

	static void Save(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const UStreamProgressSubsystem* Progress = FindSubsystem<UStreamProgressSubsystem>(World, Ar);
		const USleepSubsystem* Sleep = Progress ? FindSubsystem<USleepSubsystem>(World, Ar) : nullptr;

		//자는 도중의 시각을 저장하면 불러왔을 때 자던 시간까지 깨어 있던 것으로 계산됨
		if (Sleep && Sleep->GetState() != ESleepState::Awake)
		{
			Ar.Log(TEXT("자는 중에는 저장할 수 없음. 깨어날 때 자동 저장됨"));
			return;
		}

		if (Progress)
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

	static void Sleep(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (USleepSubsystem* Sleep = FindSubsystem<USleepSubsystem>(World, Ar))
		{
			Ar.Log(Sleep->StartSleep() ? TEXT("수면 시작") : TEXT("이미 자는 중이거나 리포트를 읽는 중"));
		}
	}

	static void AwakeHours(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		USleepSubsystem* Sleep = FindSubsystem<USleepSubsystem>(World, Ar);
		double Hours = 0.0;

		if (!Sleep)
		{
			return;
		}

		if (!ParseNumber(Args, Hours) || Hours < 0.0)
		{
			Ar.Log(TEXT("사용법: Stream.AwakeHours <0 이상 시간>"));
			return;
		}

		Sleep->SetAwakeHours(static_cast<float>(Hours));
		Ar.Logf(TEXT("깨어 있은 시간 %.1f, 졸음 %.0f%%"), Sleep->GetAwakeHours(), Sleep->GetDrowsiness() * 100.f);
	}

	using FCommandDelegate = FConsoleCommandWithWorldArgsAndOutputDeviceDelegate;

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice TimeScaleCommand(TEXT("Stream.TimeScale"), TEXT("시간 배속 변경: <배율>"), FCommandDelegate::CreateStatic(&TimeScale));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SkipToCommand(TEXT("Stream.SkipTo"), TEXT("다음 해당 시각까지 시뮬레이션하며 이동. 깨어 있은 시간은 늘지 않음: <시:분>"), FCommandDelegate::CreateStatic(&SkipTo));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice PauseCommand(TEXT("Stream.PauseClock"), TEXT("시계 정지·재개"), FCommandDelegate::CreateStatic(&PauseClock));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice AddMoneyCommand(TEXT("Stream.AddMoney"), TEXT("돈 추가: <금액>"), FCommandDelegate::CreateStatic(&AddMoney));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice WeatherCommand(TEXT("Stream.Weather"), TEXT("기후 강제: <Clear|Cloudy|Rain|Snow|Fog|Auto>"), FCommandDelegate::CreateStatic(&ForceWeather));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SeasonCommand(TEXT("Stream.Season"), TEXT("계절 강제: <Spring|Summer|Autumn|Winter|Auto>"), FCommandDelegate::CreateStatic(&ForceSeason));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice RefillCommand(TEXT("Stream.Refill"), TEXT("첫 게이지 보충: <채널 ID> [퍼센트]"), FCommandDelegate::CreateStatic(&Refill));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice ChannelCommand(TEXT("Stream.Channel"), TEXT("채널을 시작 장비까지 무료로 개설·폐쇄, 신선도 지정: <채널 ID> <Open|Close|Freshness 퍼센트>"), FCommandDelegate::CreateStatic(&Channel));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice LoanCommand(TEXT("Stream.Loan"), TEXT("다음 0시를 상환일로 지정: <Due|Overdue|Last>"), FCommandDelegate::CreateStatic(&Loan));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice RecordDeckCommand(TEXT("Stream.RecordDeck"), TEXT("레코드판 튐·뒤집기·면 끝내기·먼지: <채널 ID> <Skip|TurnOver|EndSide|Dust 퍼센트>"), FCommandDelegate::CreateStatic(&RecordDeck));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice CampfireFireCommand(TEXT("Stream.CampfireFire"), TEXT("모닥불 붙이기·끄기(비 무시), 비에 젖은 정도: <채널 ID> <Toggle|Damp 퍼센트>"), FCommandDelegate::CreateStatic(&CampfireFire));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice ClipEventCommand(TEXT("Stream.ClipEvent"), TEXT("클립 이벤트 강제 발생: <채널 ID> [이벤트 ID]"), FCommandDelegate::CreateStatic(&ForceClipEvent));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice ClipCommand(TEXT("Stream.Clip"), TEXT("진행 중인 이벤트를 클립으로 저장: <채널 ID>"), FCommandDelegate::CreateStatic(&SaveClip));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice BuyCommand(TEXT("Stream.Buy"), TEXT("상점 항목 구매: <항목 ID>"), FCommandDelegate::CreateStatic(&Buy));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SleepCommand(TEXT("Stream.Sleep"), TEXT("그 자리에서 바로 잠들기"), FCommandDelegate::CreateStatic(&Sleep));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice AwakeHoursCommand(TEXT("Stream.AwakeHours"), TEXT("깨어 있은 시간 지정: <시간>"), FCommandDelegate::CreateStatic(&AwakeHours));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SaveCommand(TEXT("Stream.Save"), TEXT("진행 저장"), FCommandDelegate::CreateStatic(&Save));
	static FAutoConsoleCommandWithWorldArgsAndOutputDevice LoadCommand(TEXT("Stream.Load"), TEXT("진행 로드"), FCommandDelegate::CreateStatic(&Load));
}
#endif
