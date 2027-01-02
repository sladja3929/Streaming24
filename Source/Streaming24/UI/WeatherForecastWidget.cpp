// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/WeatherForecastWidget.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "UI/GameTimeText.h"
#include "UI/Theme/ThemeWidgets.h"
#include "UI/WeatherDayRowWidget.h"
#include "UI/WeatherForecastEntryWidget.h"
#include "Weather/ForecastSummary.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWeatherForecastWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWeatherForecastWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "WeatherForecast"

namespace
{
	FText GetSeasonName(EStreamSeason Season)
	{
		return StaticEnum<EStreamSeason>()->GetDisplayNameTextByValue(static_cast<int64>(Season));
	}
}

UWeatherForecastWidget::UWeatherForecastWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NowColors = {
		{ EStreamWeather::Clear, FLinearColor(FColor(0x1F, 0x78, 0xC8)) },
		{ EStreamWeather::Cloudy, FLinearColor(FColor(0x54, 0x6E, 0x86)) },
		{ EStreamWeather::Rain, FLinearColor(FColor(0x35, 0x58, 0x7E)) },
		{ EStreamWeather::Snow, FLinearColor(FColor(0x4B, 0x77, 0xA3)) },
		{ EStreamWeather::Fog, FLinearColor(FColor(0x66, 0x72, 0x7D)) }
	};
}

void UWeatherForecastWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();

	if (!Clock || !Weather)
	{
		return;
	}

	Clock->OnMinuteStep.RemoveAll(this);
	Clock->OnMinuteStep.AddUObject(this, &UWeatherForecastWidget::HandleMinuteStep);
	Weather->OnScheduleChanged.RemoveAll(this);
	Weather->OnScheduleChanged.AddUObject(this, &UWeatherForecastWidget::Rebuild);
	Rebuild();
}

void UWeatherForecastWidget::HandleMinuteStep(int32 TotalMinutes)
{
	if (TotalMinutes >= RefreshMinutes)
	{
		Rebuild();
	}
	else
	{
		TimeText->SetText(FText::Format(LOCTEXT("Updated", "{0} 기준"), GameTimeText::Clock(TotalMinutes)));
	}
}

void UWeatherForecastWidget::Rebuild()
{
	const int32 Now = Clock->GetTotalMinutes();
	const UStreamTuningData& Tuning = Clock->GetTuning();
	const TArray<FWeatherPeriod> Periods = Weather->GetForecast(Tuning.Weather.ForecastHours);
	RefreshMinutes = (Now / GameTime::MinutesPerHour + 1) * GameTime::MinutesPerHour;

	if (Periods.IsEmpty())
	{
		DEBUG_LOG(TEXT("예보 구간이 없어 화면을 만들지 않음"));
		return;
	}

	RefreshMinutes = FMath::Min(RefreshMinutes, Periods[0].EndMinutes);
	SeasonText->SetText(FText::Format(LOCTEXT("Season", "{0}일차 · {1}"), Clock->GetDay(), GetSeasonName(Weather->GetSeason())));
	TimeText->SetText(FText::Format(LOCTEXT("Updated", "{0} 기준"), GameTimeText::Clock(Now)));
	SunriseText->SetText(GameTimeText::Clock(FMath::RoundToInt32(Tuning.SunriseHour * GameTime::MinutesPerHour)));
	SunsetText->SetText(GameTimeText::Clock(FMath::RoundToInt32(Tuning.SunsetHour * GameTime::MinutesPerHour)));
	RefreshNow(Periods);
	RefreshWet(Periods);
	RefreshHours(Periods);
	RefreshDays(Periods);
}

void UWeatherForecastWidget::RefreshNow(TConstArrayView<FWeatherPeriod> Periods)
{
	const int32 Now = Clock->GetTotalMinutes();
	const FWeatherPeriod& Current = Periods[0];
	const bool bNight = IsNight(Now);
	const FLinearColor* DayColor = NowColors.Find(Current.Weather);
	NowCard->SetBrushColor(bNight || !DayColor ? NightColor : *DayColor);
	NowIcon->SetIcon(UWeatherForecastEntryWidget::GetIconName(Current.Weather, bNight));
	NowText->SetText(UWeatherForecastEntryWidget::GetWeatherName(Current.Weather));
	NextText->SetText(Periods.IsValidIndex(1)
		? FText::Format(LOCTEXT("Next", "{0}까지 이어지고 그다음은 {1}"), FormatTime(Current.EndMinutes), UWeatherForecastEntryWidget::GetWeatherName(Periods[1].Weather))
		: LOCTEXT("NoNext", "예보 기간 내내 이어집니다"));
}

void UWeatherForecastWidget::RefreshWet(TConstArrayView<FWeatherPeriod> Periods)
{
	const int32 Now = Clock->GetTotalMinutes();
	const TOptional<FWetSpell> Spell = ForecastSummary::FindWetSpell(Periods, Now);
	WetIcon->SetIcon(UWeatherForecastEntryWidget::GetIconName(Spell ? Spell->Weather : EStreamWeather::Clear, false));

	if (!Spell)
	{
		WetText->SetText(LOCTEXT("Dry", "비·눈 소식 없음"));
		WetDetailText->SetText(FText::Format(LOCTEXT("DryDetail", "앞으로 {0} 동안"), GameTimeText::Duration(Clock->GetTuning().Weather.ForecastHours * GameTime::MinutesPerHour)));
		return;
	}

	const FText Name = UWeatherForecastEntryWidget::GetWeatherName(Spell->Weather);

	if (Spell->StartMinutes <= Now)
	{
		WetText->SetText(FText::Format(LOCTEXT("WetNow", "지금 {0}"), Name));
		WetDetailText->SetText(Spell->EndMinutes ? FormatWetEnd(*Spell) : LOCTEXT("WetNoEnd", "예보 기간 내내 내립니다"));
		return;
	}

	WetText->SetText(FText::Format(LOCTEXT("WetFrom", "{0}부터 {1}"), FormatTime(Spell->StartMinutes), Name));
	WetDetailText->SetText(Spell->EndMinutes ? FormatWetEnd(*Spell) : LOCTEXT("WetLong", "언제 그칠지는 아직 알 수 없습니다"));
}

FText UWeatherForecastWidget::FormatWetEnd(const FWetSpell& Spell) const
{
	const FText Time = FormatTime(*Spell.EndMinutes);
	return Spell.NextWet
		? FText::Format(LOCTEXT("WetChange", "{0}부터 {1}|hpp(으로,로) 바뀝니다"), Time, UWeatherForecastEntryWidget::GetWeatherName(*Spell.NextWet))
		: FText::Format(LOCTEXT("WetUntil", "{0}까지 내립니다"), Time);
}

void UWeatherForecastWidget::RefreshHours(TConstArrayView<FWeatherPeriod> Periods)
{
	HourList->ClearChildren();

	if (!HourClass)
	{
		DEBUG_LOG(TEXT("HourClass가 없어 시간별 예보를 만들지 않음: %s"), *GetNameSafe(this));
		return;
	}

	const int32 Now = Clock->GetTotalMinutes();
	const int32 StepMinutes = HourStep * GameTime::MinutesPerHour;
	int32 LastDay = Now / GameTime::MinutesPerDay;

	for (int32 Index = 0; Index < HourSlots; ++Index)
	{
		//첫 칸은 지금이고 다음 칸부터 간격에 맞춘 시각
		const int32 Start = Index == 0 ? Now : (Now / StepMinutes + Index) * StepMinutes;
		const TOptional<EStreamWeather> SlotWeather = ForecastSummary::GetSlotWeather(Periods, Now, Start, Index == 0 ? Now + 1 : Start + StepMinutes);
		UWeatherForecastEntryWidget* Entry = SlotWeather ? CreateWidget<UWeatherForecastEntryWidget>(this, HourClass) : nullptr;

		if (!Entry)
		{
			continue;
		}

		const int32 Hour = Start % GameTime::MinutesPerDay / GameTime::MinutesPerHour;
		const int32 Day = Start / GameTime::MinutesPerDay;
		//날짜가 바뀌고 처음 나오는 칸에는 날짜도 적음
		const FText Time = Day != LastDay ? FText::Format(LOCTEXT("DayHour", "{0} {1}시"), FormatDay(Day + 1), Hour) : FText::Format(LOCTEXT("Hour", "{0}시"), Hour);
		LastDay = Day;
		Entry->SetPeriod(Index == 0 ? LOCTEXT("Now", "지금") : Time);
		Entry->SetForecast(*SlotWeather, IsNight(Start), Index == 0);
		HourList->AddChildToHorizontalBox(Entry)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
}

void UWeatherForecastWidget::RefreshDays(TConstArrayView<FWeatherPeriod> Periods)
{
	DayList->ClearChildren();

	if (!DayRowClass)
	{
		DEBUG_LOG(TEXT("DayRowClass가 없어 날짜별 예보를 만들지 않음: %s"), *GetNameSafe(this));
		return;
	}

	//기후를 추첨하는 단위와 칸을 맞춰 한 칸에 한 기후만 들어가게 함
	const int32 SlotHours = FMath::Clamp(Clock->GetTuning().Weather.BlockHours, 1, 24);
	const int32 SlotMinutes = SlotHours * GameTime::MinutesPerHour;
	const int32 Now = Clock->GetTotalMinutes();

	if (UWeatherDayRowWidget* Header = CreateWidget<UWeatherDayRowWidget>(this, DayRowClass))
	{
		Header->SetDay(FText::GetEmpty(), FText::GetEmpty());
		DayList->AddChild(Header);

		for (int32 Hour = 0; Hour < 24; Hour += SlotHours)
		{
			if (UWeatherForecastEntryWidget* Cell = Header->AddCell())
			{
				Cell->SetHeader(FText::Format(LOCTEXT("HourRange", "{0}~{1}시"), Hour, Hour + SlotHours));
			}
		}
	}

	for (int32 Day = Clock->GetDay(); (Day - 1) * GameTime::MinutesPerDay < Periods.Last().EndMinutes; ++Day)
	{
		UWeatherDayRowWidget* Row = CreateWidget<UWeatherDayRowWidget>(this, DayRowClass);

		if (!Row)
		{
			break;
		}

		const int32 DayStart = (Day - 1) * GameTime::MinutesPerDay;
		const FText DayNumber = FText::Format(LOCTEXT("Day", "{0}일차"), Day);
		const FText Name = FormatDay(Day);
		const FText SeasonName = GetSeasonName(Weather->GetSeasonAt(DayStart));
		Row->SetDay(Name, Name.EqualTo(DayNumber) ? SeasonName : FText::Format(LOCTEXT("Season", "{0}일차 · {1}"), Day, SeasonName));
		DayList->AddChild(Row);

		for (int32 Start = DayStart; Start < DayStart + GameTime::MinutesPerDay; Start += SlotMinutes)
		{
			UWeatherForecastEntryWidget* Cell = Row->AddCell();

			if (!Cell)
			{
				break;
			}

			if (const TOptional<EStreamWeather> SlotWeather = ForecastSummary::GetSlotWeather(Periods, Now, Start, Start + SlotMinutes))
			{
				Cell->SetForecast(*SlotWeather, IsNight(Start + SlotMinutes / 2), Now >= Start && Now < Start + SlotMinutes);
			}
			else
			{
				Cell->SetUnknown();
			}
		}
	}
}

bool UWeatherForecastWidget::IsNight(int32 TotalMinutes) const
{
	const float Hour = static_cast<float>(TotalMinutes % GameTime::MinutesPerDay) / GameTime::MinutesPerHour;
	return Hour < Clock->GetTuning().SunriseHour || Hour >= Clock->GetTuning().SunsetHour;
}

FText UWeatherForecastWidget::FormatDay(int32 Day) const
{
	switch (Day - Clock->GetDay())
	{
	case 0:
		return LOCTEXT("Today", "오늘");
	case 1:
		return LOCTEXT("Tomorrow", "내일");
	case 2:
		return LOCTEXT("DayAfterTomorrow", "모레");
	default:
		return FText::Format(LOCTEXT("Day", "{0}일차"), Day);
	}
}

FText UWeatherForecastWidget::FormatTime(int32 TotalMinutes) const
{
	return FText::Format(LOCTEXT("DayTime", "{0} {1}"), FormatDay(TotalMinutes / GameTime::MinutesPerDay + 1), GameTimeText::Clock(TotalMinutes));
}

void UWeatherForecastWidget::NativeDestruct()
{
	if (Clock)
	{
		Clock->OnMinuteStep.RemoveAll(this);
	}

	if (Weather)
	{
		Weather->OnScheduleChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
