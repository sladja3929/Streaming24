// Fill out your copyright notice in the Description page of Project Settings.

#include "Sleep/SleepSubsystem.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Interaction/StreamAction.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSleepSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSleepSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<bool> CVarStreamForcedSleep(TEXT("Stream.ForcedSleep"), true, TEXT("깨어 있는 시간 상한을 넘기면 잠듦 (0/1)"));
#endif

void USleepSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();
	Weather = Collection.InitializeDependency<UWeatherSubsystem>();
	Simulation = Collection.InitializeDependency<UBroadcastSimSubsystem>();

	//시계 신호는 구독자 사이의 순서가 보장되지 않으므로 방송 계산이 끝난 신호를 사용
	Simulation->OnMinuteSimulated.AddUObject(this, &USleepSubsystem::HandleMinuteSimulated);
	Progress->OnProgressLoaded.AddUObject(this, &USleepSubsystem::HandleProgressLoaded);
}

bool USleepSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId USleepSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USleepSubsystem, STATGROUP_Tickables);
}

void USleepSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!GetWorld()->HasBegunPlay())
	{
		return;
	}

	switch (State)
	{
	case ESleepState::Awake:
#if !UE_BUILD_SHIPPING
		if (!CVarStreamForcedSleep.GetValueOnGameThread())
		{
			break;
		}
#endif

		if (GetAwakeHours() >= Clock->GetTuning().MaxAwakeHours)
		{
			DEBUG_LOG(TEXT("깨어 있는 시간 상한을 넘겨 잠듦"));
			StartSleep();
		}

		break;
	case ESleepState::FallingAsleep:
		FallAsleepRemaining -= DeltaTime;

		if (FallAsleepRemaining <= 0.f)
		{
			State = ESleepState::Sleeping;
		}

		break;
	case ESleepState::Sleeping:
		AdvanceSleep(DeltaTime);
		break;
	case ESleepState::Report:
		break;
	}
}

bool USleepSubsystem::StartSleep()
{
	//0시 정산으로 게임 오버가 된 프레임에 상한 수면이 겹칠 수 있음
	if (State != ESleepState::Awake || Progress->IsGameOver())
	{
		return false;
	}

	State = ESleepState::FallingAsleep;
	FallAsleepRemaining = Clock->GetTuning().FallAsleepSeconds;
	WakeMinutes = GetExpectedWakeMinutes();
	PendingMinutes = 0.f;
	bClockWasPaused = Clock->IsClockPaused();
	Clock->SetClockPaused(true);
	Simulation->SetSleepStart(Clock->GetTotalMinutes());
	Recorder.Begin(Clock->GetTotalMinutes(), Weather->GetWeather(), Progress->GetChannels());

	DEBUG_LOG(TEXT("수면 시작: %d일차 %02d:%02d, 깨어 있던 시간 %.1f"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), GetAwakeHours());
	Progress->RecordAction(StreamAction::Sleep);
	OnSleepStarted.Broadcast();
	return true;
}

void USleepSubsystem::AdvanceSleep(float DeltaTime)
{
	const float MinutesPerSecond = GetSleepMinutes() / FMath::Max(Clock->GetTuning().SleepRealSeconds, 0.1f);
	PendingMinutes += DeltaTime * MinutesPerSecond;

	const int32 Minutes = FMath::Min(FMath::FloorToInt32(PendingMinutes), WakeMinutes - Clock->GetTotalMinutes());
	PendingMinutes -= FMath::FloorToFloat(PendingMinutes);

	if (Minutes > 0)
	{
		Clock->AdvanceMinutes(Minutes);
	}

	if (Clock->GetTotalMinutes() >= WakeMinutes)
	{
		WakeUp();
	}
}

void USleepSubsystem::WakeUp()
{
	State = ESleepState::Report;
	Simulation->SetSleepStart(INDEX_NONE);
	Report = Recorder.Finish(Progress->GetChannels());

	//0시에 잠들었으면 그날 정산은 잠들기 전에 이미 끝남
	if (const FDailySettlement& Settlement = Progress->GetLastSettlement(); Settlement.IsValid() && Settlement.TotalMinutes > Report.StartMinutes)
	{
		Report.Settlement = Settlement;
	}

	Progress->SetWakeMinutes(Clock->GetTotalMinutes());
	Report.bGameOver = Progress->IsGameOver();
	Report.bSaved = Progress->SaveProgress();
	Progress->SaveWake();

	DEBUG_LOG(TEXT("기상: %d일차 %02d:%02d, 수면 중 수익 %.1f"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Report.GetRevenue());
	OnReportReady.Broadcast();
}

void USleepSubsystem::DismissReport()
{
	if (State == ESleepState::Report)
	{
		Progress->RecordAction(StreamAction::DismissReport);
		EndSleep();
	}
}

void USleepSubsystem::EndSleep()
{
	State = ESleepState::Awake;
	Simulation->SetSleepStart(INDEX_NONE);
	Clock->SetClockPaused(bClockWasPaused);
	OnSleepEnded.Broadcast();
}

float USleepSubsystem::GetAwakeHours() const
{
	return static_cast<float>((Clock->GetSmoothTotalMinutes() - Progress->GetWakeMinutes()) / GameTime::MinutesPerHour);
}

int32 USleepSubsystem::GetExpectedWakeMinutes() const
{
	return Clock->GetTotalMinutes() + GetSleepMinutes();
}

int32 USleepSubsystem::GetSleepMinutes() const
{
	return FMath::Max(FMath::RoundToInt32(Clock->GetTuning().SleepHours * GameTime::MinutesPerHour), 1);
}

float USleepSubsystem::GetDrowsiness() const
{
	//잠드는 동안에는 화면이 다 어두워질 때까지 유지
	if (State == ESleepState::Sleeping || State == ESleepState::Report)
	{
		return 0.f;
	}

	const UStreamTuningData& Tuning = Clock->GetTuning();
	const float RemainingHours = Tuning.MaxAwakeHours - GetAwakeHours();
	return Tuning.DrowsyHours > 0.f ? FMath::Clamp(1.f - RemainingHours / Tuning.DrowsyHours, 0.f, 1.f) : 0.f;
}

void USleepSubsystem::SetAwakeHours(float Hours)
{
	Progress->SetWakeMinutes(Clock->GetTotalMinutes() - FMath::RoundToInt32(Hours * GameTime::MinutesPerHour));
}

bool USleepSubsystem::SkipMinutes(int32 Minutes)
{
	if (State != ESleepState::Awake)
	{
		return false;
	}

	Clock->AdvanceMinutes(Minutes);
	Progress->SetWakeMinutes(Progress->GetWakeMinutes() + Minutes);
	return true;
}

void USleepSubsystem::HandleMinuteSimulated(int32 TotalMinutes)
{
	if (State == ESleepState::Sleeping)
	{
		Recorder.Record(TotalMinutes, Weather->GetWeather(), Progress->GetChannels());
	}
}

void USleepSubsystem::HandleProgressLoaded()
{
	//불러온 진행과 맞지 않는 수면은 버림
	if (State != ESleepState::Awake)
	{
		EndSleep();
	}

	//자동 저장은 리포트를 닫기 전에 일어남. 불러오면 리포트가 다시 뜨지 않으므로 본 것으로 맞춤
	if (Progress->GetActionCount(StreamAction::DismissReport) < Progress->GetActionCount(StreamAction::Sleep))
	{
		Progress->RecordAction(StreamAction::DismissReport);
	}
}
