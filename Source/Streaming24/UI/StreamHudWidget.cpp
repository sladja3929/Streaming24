// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/StreamHudWidget.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Settings/StreamGameUserSettings.h"
#include "UI/GameTimeText.h"
#include "UI/HudChannelEntryWidget.h"
#include "UI/InteractionPromptWidget.h"
#include "UI/MissionListWidget.h"
#include "UI/Theme/ThemePaintWidgets.h"
#include "UI/Theme/ThemeWidgets.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamHudWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamHudWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "StreamHud"

void UStreamHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	Weather = GetWorld()->GetSubsystem<UWeatherSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	MessagePanel->SetVisibility(ESlateVisibility::Collapsed);

	if (!ChannelEntryClass)
	{
		DEBUG_LOG(TEXT("ChannelEntryClass가 없어 채널 상태를 표시하지 않음: %s"), *GetNameSafe(GetClass()));
	}
}

void UStreamHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	MessagePanel->SetVisibility(GetWorld()->GetTimeSeconds() < MessageEndTime ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const AStreamPlayerController* Controller = GetOwningPlayer<AStreamPlayerController>();
	const AStreamPlayerCharacter* Player = GetOwningPlayerPawn<AStreamPlayerCharacter>();
	const bool bShown = Controller && Player && !Controller->IsScreenOpen();
	const ESlateVisibility PanelVisibility = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	StatusPanel->SetVisibility(PanelVisibility);
	Prompt->SetVisibility(PanelVisibility);

	if (!bShown)
	{
		return;
	}

	RefreshTime();
	RefreshMoney();
	RefreshChannels();
	PipHint->SetVisibility(Controller->GetHandheld() || ChannelEntries.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	const bool bMissionsShown = UStreamGameUserSettings::Get()->AreMissionsShown();
	MissionList->Advance(InDeltaTime, bMissionsShown);
	Prompt->Refresh(*Player, bMissionsShown && OnGetMissionKeys.IsBound() ? OnGetMissionKeys.Execute(*Player) : TArray<FName>());
}

void UStreamHudWidget::ShowMessage(const FText& Text, float Seconds)
{
	MessageText->SetText(Text);
	MessageEndTime = GetWorld()->GetTimeSeconds() + Seconds;
}

void UStreamHudWidget::RefreshTime()
{
	const int32 Minutes = Clock->GetTotalMinutes();

	if (ShownMinutes != Minutes)
	{
		ShownMinutes = Minutes;
		DayText->SetText(FText::Format(LOCTEXT("Day", "{0}일차"), Clock->GetDay()));
		ClockText->SetText(GameTimeText::Clock(Minutes));
		SkyDial->SetTime(Clock->GetSmoothMinuteOfDay(), Clock->GetTuning());
	}

	const bool bNight = Clock->GetPhase() == EDayPhase::Night;
	const EStreamWeather CurrentWeather = Weather->GetWeather();

	if (bShownNight == bNight && ShownWeather == CurrentWeather)
	{
		return;
	}

	bShownNight = bNight;
	ShownWeather = CurrentWeather;
	WeatherText->SetText(StreamWeather::GetWeatherName(static_cast<int32>(CurrentWeather)));

	//맑은 밤에는 해 대신 별 표시
	const bool bClearNight = CurrentWeather == EStreamWeather::Clear && bNight;
	WeatherIcon->SetIcon(bClearNight ? FName(TEXT("Weather_ClearNight")) : UStreamUITheme::MakeIconName(TEXT("Weather_"), CurrentWeather));
}

void UStreamHudWidget::RefreshMoney()
{
	const int64 Money = FMath::FloorToInt64(Progress->GetMoney());

	if (ShownMoney != Money)
	{
		ShownMoney = Money;
		MoneyText->SetText(FText::Format(LOCTEXT("Money", "{0}원"), FText::AsNumber(Money)));
	}
}

void UStreamHudWidget::RefreshChannels()
{
	if (!ChannelEntryClass)
	{
		return;
	}

	const TArray<FChannelState>& Channels = Progress->GetChannels();

	//개설이나 로드로 늘거나 줄면 맞춤
	while (ChannelEntries.Num() > Channels.Num())
	{
		ChannelEntries.Pop()->RemoveFromParent();
	}

	for (int32 Index = 0; Index < Channels.Num(); ++Index)
	{
		if (!ChannelEntries.IsValidIndex(Index))
		{
			UHudChannelEntryWidget* Entry = CreateWidget<UHudChannelEntryWidget>(this, ChannelEntryClass);
			ChannelList->AddChild(Entry);
			ChannelEntries.Add(Entry);
		}

		if (ChannelEntries[Index]->GetChannelId() != Channels[Index].ChannelId)
		{
			ChannelEntries[Index]->SetChannel(Channels[Index].ChannelId);
		}

		ChannelEntries[Index]->SetState(Channels[Index].BroadcastState);
	}
}

#undef LOCTEXT_NAMESPACE
