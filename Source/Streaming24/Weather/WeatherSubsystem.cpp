// Fill out your copyright notice in the Description page of Project Settings.

#include "Weather/WeatherSubsystem.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/StreamTuningData.h"
#include "Progress/StreamProgressSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();

	Clock->OnMinuteStep.AddUObject(this, &UWeatherSubsystem::HandleMinuteStep);
	Progress->OnProgressLoaded.AddUObject(this, &UWeatherSubsystem::HandleProgressLoaded);

	Surface = MakeSchedule().CalculateSurface(Clock->GetTotalMinutes());
	NotifiedWeather = GetWeather();
}

bool UWeatherSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FWeatherSchedule UWeatherSubsystem::MakeSchedule() const
{
	const UStreamTuningData& Tuning = Clock->GetTuning();
	return FWeatherSchedule{ Tuning.Weather, Tuning.PhaseSchedule, Progress->GetWeatherSeed(), ForcedSeason };
}

EStreamWeather UWeatherSubsystem::GetWeather() const
{
	return ForcedWeather ? *ForcedWeather : MakeSchedule().GetWeather(Clock->GetTotalMinutes());
}

EStreamSeason UWeatherSubsystem::GetSeason() const
{
	return MakeSchedule().GetSeason(Clock->GetTotalMinutes());
}

FWeatherWeights UWeatherSubsystem::GetWeatherWeights() const
{
	if (ForcedWeather)
	{
		FWeatherWeights Weights;
		Weights[*ForcedWeather] = 1.f;
		return Weights;
	}

	const double StepProgress = Clock->GetSmoothMinuteOfDay() - Clock->GetMinuteOfDay();
	return MakeSchedule().GetWeights(Clock->GetTotalMinutes() + StepProgress);
}

TArray<FWeatherPeriod> UWeatherSubsystem::GetForecast(int32 Hours) const
{
	const int32 Now = Clock->GetTotalMinutes();
	return MakeSchedule().GetPeriods(Now, Now + Hours * GameTime::MinutesPerHour);
}

void UWeatherSubsystem::SetForcedWeather(TOptional<EStreamWeather> InWeather)
{
	ForcedWeather = InWeather;
	NotifyIfChanged();
}

void UWeatherSubsystem::SetForcedSeason(TOptional<EStreamSeason> InSeason)
{
	ForcedSeason = InSeason;
	NotifyIfChanged();
	OnScheduleChanged.Broadcast();
}

void UWeatherSubsystem::HandleMinuteStep(int32 TotalMinutes)
{
	//방금 지나간 1분의 기후로 진행해 로드할 때의 복원 결과와 일치
	const EStreamWeather Passed = ForcedWeather ? *ForcedWeather : MakeSchedule().GetWeather(TotalMinutes - 1);
	Surface.Advance(Passed, Clock->GetTuning().Weather, 1.f);
	NotifyIfChanged();
}

void UWeatherSubsystem::HandleProgressLoaded()
{
	//지면 상태는 저장하지 않고 일정에서 복원
	Surface = MakeSchedule().CalculateSurface(Clock->GetTotalMinutes());
	NotifyIfChanged();
	OnScheduleChanged.Broadcast();
}

void UWeatherSubsystem::NotifyIfChanged()
{
	const EStreamWeather Weather = GetWeather();

	if (Weather == NotifiedWeather)
	{
		return;
	}

	NotifiedWeather = Weather;
	DEBUG_LOG(TEXT("기후 변경: %d일차 %02d:%02d %s"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), *UEnum::GetValueAsString(Weather));
	OnWeatherChanged.Broadcast(Weather);
}
