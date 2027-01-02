// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ChannelAnalyticsWidget.generated.h"

class UTextBlock;
class UThemeTextBlock;
class UTrendChart;
struct FChannelState;

//채널이 얼마를 벌고 얼마나 크고 있는지 한눈에 보는 분석 화면
//지금 형편을 한 문장으로 먼저 말하고, 숫자와 그래프는 그 말을 확인하는 데 씀
UCLASS(Abstract)
class STREAMING24_API UChannelAnalyticsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void Refresh(const FChannelState& State, int32 TotalMinutes);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> HeadlineText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AdviceText;

	//하루에 버는 돈
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DailyRevenueText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DailyRevenueNote;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TodayRevenueText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TodayRevenueNote;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SubscribersText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SubscribersNote;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ViewersText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ViewersNote;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTrendChart> SubscribersChart;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTrendChart> RevenueChart;

	//지금까지 번 돈
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TotalRevenueText;

	//하루가 지나지 않아 그래프를 그릴 수 없을 때의 안내
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SubscribersEmpty;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RevenueEmpty;
#pragma endregion

private:
#pragma region "Private Functions"
	void RefreshAdvice(const FChannelState& State, int32 TotalMinutes);
	void RefreshNumbers(const FChannelState& State);
	void RefreshCharts(const FChannelState& State);
#pragma endregion
};
