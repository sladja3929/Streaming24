// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/StreamHudWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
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
#include "UI/MissionKey.h"
#include "UI/MissionListWidget.h"
#include "UI/MoneyFormat.h"
#include "UI/PipHandheldWidget.h"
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

	//0시 정산과 함께 잠들면 정산 안내를 볼 수 없으므로 일어난 뒤에 이어서 표시
	const bool bAsleep = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>()->IsAsleep();

	if (!bAsleep && !QueuedMessages.IsEmpty() && GetWorld()->GetTimeSeconds() >= MessageEndTime)
	{
		const TPair<FText, float> Next = QueuedMessages[0];
		QueuedMessages.RemoveAt(0);
		ShowMessage(Next.Key, Next.Value);
	}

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

	const bool bMissionsShown = UStreamGameUserSettings::Get()->AreMissionsShown();
	MissionList->Advance(InDeltaTime, bMissionsShown);
	const TArray<FName> MissionKeys = bMissionsShown && OnGetMissionKeys.IsBound() ? OnGetMissionKeys.Execute(*Player) : TArray<FName>();
	Prompt->Refresh(*Player, MissionKeys);
	RefreshHandheld(Controller->GetHandheld(), MissionKeys);
}

void UStreamHudWidget::ShowMessage(const FText& Text, float Seconds)
{
	MessageText->SetText(Text);
	MessageEndTime = GetWorld()->GetTimeSeconds() + Seconds;
}

void UStreamHudWidget::ClearMessages()
{
	QueuedMessages.Reset();
	MessageEndTime = 0.0;
	//게임이 멈춘 동안에도 바로 사라지게 함
	MessagePanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UStreamHudWidget::QueueMessage(const FText& Text, float Seconds)
{
	QueuedMessages.Emplace(Text, Seconds);
}

void UStreamHudWidget::RefreshHandheld(UPipHandheldWidget* Handheld, TConstArrayView<FName> MissionKeys)
{
	if (Handheld)
	{
		Handheld->SetMissionKeys(MissionKeys);
	}

	PipHint->SetVisibility(Handheld || ChannelEntries.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	const bool bMission = MissionKeys.Contains(MissionKey::Handheld);
	//조작 목록의 강조와 같은 박자로 외곽선이 굵어졌다 얇아짐
	PipHint->SetOutline(EStreamUIColor::Mission, bMission ? FMath::Lerp(2.f, 6.f, GetMissionBeat()) : 0.f);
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
	const double Money = Progress->GetMoney();

	if (ShownMoneyCents != MoneyFormat::ToCents(Money))
	{
		ShownMoneyCents = MoneyFormat::ToCents(Money);
		MoneyText->SetText(MoneyFormat::Text(Money));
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

		ChannelEntries[Index]->SetState(Channels[Index]);
	}
}

#undef LOCTEXT_NAMESPACE
