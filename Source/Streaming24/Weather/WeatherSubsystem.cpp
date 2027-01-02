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

//디버그 패널에서 사용. 0 미만이면 기후를 따름
static TAutoConsoleVariable<float> CVarPrecipitationOverride(TEXT("Stream.PrecipitationOverride"), -1.f, TEXT("비·눈의 세기 강제 (0~1, -1이면 자동). 기후가 비나 눈일 때만 적용되며, 모닥불이 비에 젖는 속도도 바뀜"), ECVF_Cheat);

void UWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();

	Clock->OnMinuteStep.AddUObject(this, &UWeatherSubsystem::HandleMinuteStep);
	Progress->OnProgressLoaded.AddUObject(this, &UWeatherSubsystem::RefreshSchedule);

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
	return FWeatherSchedule{ Tuning.Weather, Tuning.PhaseSchedule, Progress->GetWeatherSeed(), ForcedSeason, Progress->GetWeatherOverrides() };
}

EStreamWeather UWeatherSubsystem::GetWeather() const
{
	return ForcedWeather ? *ForcedWeather : MakeSchedule().GetWeather(Clock->GetTotalMinutes());
}

EStreamSeason UWeatherSubsystem::GetSeason() const
{
	return GetSeasonAt(Clock->GetTotalMinutes());
}

EStreamSeason UWeatherSubsystem::GetSeasonAt(int32 TotalMinutes) const
{
	return MakeSchedule().GetSeason(TotalMinutes);
}

FWeatherWeights UWeatherSubsystem::GetWeatherWeights() const
{
	return GetWeightsAt(Clock->GetSmoothTotalMinutes());
}

FWeatherWeights UWeatherSubsystem::GetWeightsAt(double TotalMinutes) const
{
	if (ForcedWeather)
	{
		FWeatherWeights Weights;
		Weights[*ForcedWeather] = 1.f;
		return Weights;
	}

	return MakeSchedule().GetWeights(TotalMinutes);
}

float UWeatherSubsystem::GetRainStrength() const
{
	return ApplyPrecipitationOverride(Clock->GetTuning().Weather.GetBlendedLook(GetWeightsAt(Clock->GetTotalMinutes())).RainAmount);
}

float UWeatherSubsystem::ApplyPrecipitationOverride(float Amount)
{
	const float Override = CVarPrecipitationOverride.GetValueOnGameThread();
	return Override >= 0.f && Amount > 0.f ? FMath::Min(Override, 1.f) : Amount;
}

TArray<FWeatherPeriod> UWeatherSubsystem::GetForecast(int32 Hours) const
{
	const int32 Now = Clock->GetTotalMinutes();
	return MakeSchedule().GetPeriods(Now, Now + Hours * GameTime::MinutesPerHour);
}

void UWeatherSubsystem::SetScheduleOverrides(TArray<FWeatherPeriod> Overrides)
{
	Progress->SetWeatherOverrides(MoveTemp(Overrides));
	RefreshSchedule();
}

int32 UWeatherSubsystem::GetNextBlockMinutes() const
{
	const int32 BlockMinutes = FMath::Max(Clock->GetTuning().Weather.BlockHours, 1) * GameTime::MinutesPerHour;
	return (Clock->GetTotalMinutes() / BlockMinutes + 1) * BlockMinutes;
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

void UWeatherSubsystem::RefreshSchedule()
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

void UWeatherSubsystem::Deinitialize()
{
	//콘솔 변수는 에디터가 켜져 있는 동안 남으므로 다음 플레이로 넘어가지 않게 되돌림
	CVarPrecipitationOverride->SetWithCurrentPriority(-1.f);

	Super::Deinitialize();
}
