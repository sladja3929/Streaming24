// Fill out your copyright notice in the Description page of Project Settings.

#include "Debug/StreamDebugOverlay.h"

#if !UE_BUILD_SHIPPING
#include "CanvasItem.h"
#include "Clock/GameClockSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamDebugOverlay, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamDebugOverlay, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

static TAutoConsoleVariable<bool> CVarStreamDebugOverlay(TEXT("Stream.DebugOverlay"), true, TEXT("시각·기후·돈·채널 상태 표시 (0/1)"));

namespace
{
	template <typename EnumType>
	FString EnumText(EnumType Value)
	{
		return StaticEnum<EnumType>()->GetDisplayNameTextByValue(static_cast<int64>(Value)).ToString();
	}

	FString DescribeChannel(const FChannelState& Channel)
	{
		FString Gauges;

		for (const float Gauge : Channel.Gauges)
		{
			Gauges += FString::Printf(TEXT(" %.0f%%"), Gauge * 100.f);
		}

		return FString::Printf(TEXT("%s [%s] 게이지%s | 시청자 %.0f | 구독자 %.0f | 시간당 %.1f"), *Channel.ChannelId.ToString(), *EnumText(Channel.BroadcastState),
			Gauges.IsEmpty() ? TEXT(" 없음") : *Gauges, Channel.Viewers, Channel.Subscribers, Channel.RevenuePerHour);
	}
}

void StreamDebugOverlay::Draw(UCanvas& Canvas, const UWorld& World)
{
	const UGameClockSubsystem* Clock = World.GetSubsystem<UGameClockSubsystem>();
	const UWeatherSubsystem* Weather = World.GetSubsystem<UWeatherSubsystem>();
	const UStreamProgressSubsystem* Progress = World.GetSubsystem<UStreamProgressSubsystem>();

	if (!CVarStreamDebugOverlay.GetValueOnGameThread() || !Clock || !Weather || !Progress)
	{
		return;
	}

	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%d일차 %02d:%02d %s | 배속 x%g%s"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), *EnumText(Clock->GetPhase()), Clock->GetTimeScale(), Clock->IsClockPaused() ? TEXT(" (정지)") : TEXT("")));
	Lines.Add(FString::Printf(TEXT("기후 %s%s | 돈 %.0f"), *EnumText(Weather->GetWeather()), Weather->IsWeatherForced() ? TEXT(" (강제)") : TEXT(""), Progress->GetMoney()));

	for (const FChannelState& Channel : Progress->GetChannels())
	{
		Lines.Add(DescribeChannel(Channel));
	}

	if (Progress->GetChannels().IsEmpty())
	{
		Lines.Add(TEXT("운영 중인 채널 없음"));
	}

	FCanvasTextItem Item(FVector2D(16.0, 16.0), FText::FromString(FString::Join(Lines, TEXT("\n"))), FCoreStyle::GetDefaultFontStyle("Regular", 14), FLinearColor::White);
	//Font가 비어 있으면 엔진이 그리기를 건너뜀
	Item.Font = GEngine->GetMediumFont();
	Item.EnableShadow(FLinearColor::Black);
	Canvas.DrawItem(Item);
}
#endif
