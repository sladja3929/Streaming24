// Fill out your copyright notice in the Description page of Project Settings.

#include "Debug/StreamDebugOverlay.h"

#if !UE_BUILD_SHIPPING
#include "Broadcast/BroadcastSimSubsystem.h"
#include "CanvasItem.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/StreamTuningData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Sleep/SleepSubsystem.h"
#include "Styling/CoreStyle.h"
#include "Weather/WeatherSubsystem.h"
#include "Weather/WeatherVisuals.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamDebugOverlay, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamDebugOverlay, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

static TAutoConsoleVariable<bool> CVarStreamDebugOverlay(TEXT("Stream.DebugOverlay"), false, TEXT("시각·기후·돈·채널 상태 표시 (0/1)"));

namespace
{
	template <typename EnumType>
	FString EnumText(EnumType Value)
	{
		return StaticEnum<EnumType>()->GetDisplayNameTextByValue(static_cast<int64>(Value)).ToString();
	}

	FString DescribeChannel(const FChannelState& Channel, const UBroadcastSimSubsystem& Simulation)
	{
		FString Gauges;

		for (const float Gauge : Channel.Gauges)
		{
			Gauges += FString::Printf(TEXT(" %.0f%%"), Gauge * 100.f);
		}

		FString Stock;

		for (const TPair<FName, int32>& Material : Channel.MaterialStock)
		{
			Stock += FString::Printf(TEXT(" %s %d"), *Material.Key.ToString(), Material.Value);
		}

		if (!Channel.LoadedMaterialId.IsNone())
		{
			Stock += FString::Printf(TEXT(" (올린 것 %s)"), *Channel.LoadedMaterialId.ToString());
		}

		//레코드판 채널만 자리를 기록함
		const FRecordDeckState& Deck = Channel.Record;

		if (Deck.bEmpty)
		{
			Stock += FString::Printf(TEXT(" | 판을 집은 지 %d분"), Deck.EmptyMinutes);
		}
		else if (!Deck.Slots.IsEmpty())
		{
			Stock += FString::Printf(TEXT(" | %s 먼지 %.0f%%%s"), Deck.bBackSide ? TEXT("뒷면") : TEXT("앞면"), Deck.Dust.FindRef(Channel.LoadedMaterialId).Get(Deck.bBackSide) * 100.f,
				Deck.bSkipping ? *FString::Printf(TEXT(" 튀는 중 %d분"), Deck.SkipMinutes) : TEXT(""));
		}

		for (int32 Index = 0; Deck.Slots.Num() > 1 && Index < Deck.Slots.Num(); ++Index)
		{
			const FRecordSlot& Slot = Deck.Slots[Index];
			const bool bPlaying = !Deck.bEmpty && Deck.PlaySlot == Index;
			Stock += FString::Printf(TEXT(" | %d번 %s%s"), Index + 1, Slot.DiscId.IsNone() ? TEXT("빈자리") : *Slot.DiscId.ToString(), bPlaying ? TEXT(" 올림") : Slot.bPlayed ? TEXT(" 다 틂") : TEXT(""));
		}

		//모닥불 채널만 불 상태를 기록함
		if (Channel.Campfire.bOut)
		{
			Stock += TEXT(" | 불 꺼짐");
		}
		else if (Channel.Campfire.Dampness > 0.f)
		{
			Stock += FString::Printf(TEXT(" | 비에 젖음 %.0f%%"), Channel.Campfire.Dampness * 100.f);
		}

		FString Target;

		if (const TOptional<FViewerTarget> ViewerTarget = Simulation.GetViewerTarget(Channel.ChannelId); ViewerTarget && Channel.BroadcastState == EBroadcastState::Live)
		{
			Target = FString::Printf(TEXT(" → %.1f (배율 %.2f, 품질 %.2f)"), ViewerTarget->Viewers, ViewerTarget->Multiplier, ViewerTarget->Quality);
		}

		const FString ClipEvent = Channel.ActiveClipEvent.IsActive() ? FString::Printf(TEXT("%s%s"), *Channel.ActiveClipEvent.EventId.ToString(), Channel.ActiveClipEvent.bSaved ? TEXT(" 저장됨") : TEXT("")) : FString(TEXT("없음"));

		return FString::Printf(TEXT("%s [%s] 게이지%s | 재고%s | 시청자 %.1f%s | 구독자 %.1f | 신선도 %.0f%% | 시간당 %.2f | 누적 %.2f | 클립 이벤트 %s, 유입 보너스 %.1f"), *Channel.ChannelId.ToString(), *EnumText(Channel.BroadcastState),
			Gauges.IsEmpty() ? TEXT(" 없음") : *Gauges, Stock.IsEmpty() ? TEXT(" 없음") : *Stock, Channel.Viewers, *Target, Channel.Subscribers, Channel.Freshness * 100.0, Channel.RevenuePerHour, Channel.TotalRevenue, *ClipEvent, Channel.ClipInflow);
	}
}

void StreamDebugOverlay::Draw(UCanvas& Canvas, const UWorld& World)
{
	const UGameClockSubsystem* Clock = World.GetSubsystem<UGameClockSubsystem>();
	const UWeatherSubsystem* Weather = World.GetSubsystem<UWeatherSubsystem>();
	const UStreamProgressSubsystem* Progress = World.GetSubsystem<UStreamProgressSubsystem>();
	const UBroadcastSimSubsystem* Simulation = World.GetSubsystem<UBroadcastSimSubsystem>();
	const USleepSubsystem* Sleep = World.GetSubsystem<USleepSubsystem>();

	if (!CVarStreamDebugOverlay.GetValueOnGameThread() || !Clock || !Weather || !Progress || !Simulation || !Sleep)
	{
		return;
	}

	const FLoanPayment Payment = Progress->GetNextPayment();
	const FString LoanText = Payment.IsValid() ? FString::Printf(TEXT("%d일차 %.0f (연체 %.0f, %d번 남음)"), Payment.TotalMinutes / GameTime::MinutesPerDay + 1, Payment.Amount, Payment.Overdue, Payment.RemainingCount) : FString(TEXT("없음"));
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%d일차 %02d:%02d %s | 배속 x%g%s | 깨어 있은 시간 %.1f / %.0f, 졸음 %.0f%%"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), *EnumText(Clock->GetPhase()), Clock->GetTimeScale(), Clock->IsClockPaused() ? TEXT(" (정지)") : TEXT(""),
		Sleep->GetAwakeHours(), Clock->GetTuning().MaxAwakeHours, Sleep->GetDrowsiness() * 100.f));
	Lines.Add(FString::Printf(TEXT("%s%s %s%s (젖음 %.0f%%, 눈 %.0f%%%s) | 돈 %.2f, 정산 예정 %.2f | 누적 수익 %.2f | 다음 상환 %s"), *EnumText(Weather->GetSeason()), Weather->IsSeasonForced() ? TEXT(" (강제)") : TEXT(""), *EnumText(Weather->GetWeather()), Weather->IsWeatherForced() ? TEXT(" (강제)") : TEXT(""),
		Weather->GetSurface().Wetness * 100.f, Weather->GetSurface().SnowCover * 100.f, AWeatherVisuals::IsSurfaceOverridden() ? TEXT(", 화면만 강제") : TEXT(""), Progress->GetMoney(), Progress->GetPendingRevenue(), Progress->GetTotalRevenue(), *LoanText));

	for (const FChannelState& Channel : Progress->GetChannels())
	{
		Lines.Add(DescribeChannel(Channel, *Simulation));
	}

	for (const FChannelState& Channel : Progress->GetClosedChannels())
	{
		Lines.Add(FString::Printf(TEXT("%s [%s]"), *Channel.ChannelId.ToString(), Channel.bNeverOpened ? TEXT("개설 전") : TEXT("폐쇄됨")));
	}

	if (Progress->GetChannels().IsEmpty())
	{
		Lines.Add(TEXT("운영 중인 채널 없음"));
	}

	//HUD의 시각 표시와 임무 목록(네 줄)을 가리지 않도록 그 아래에서 시작. HUD 크기가 화면 높이를 따르므로 비율로 지정
	FCanvasTextItem Item(FVector2D(16.0, Canvas.ClipY * 0.31), FText::FromString(FString::Join(Lines, TEXT("\n"))), FCoreStyle::GetDefaultFontStyle("Regular", 14), FLinearColor::White);
	//Font가 비어 있으면 엔진이 그리기를 건너뜀
	Item.Font = GEngine->GetMediumFont();
	Item.EnableShadow(FLinearColor::Black);
	Canvas.DrawItem(Item);
}
#endif
