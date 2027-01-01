// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/Theme/StreamUITheme.h"
#include "SleepReportEntryWidget.generated.h"

class UChannelDefinition;
class UTextBlock;
struct FSleepChannelReport;

//수면 리포트의 채널 하나. 무엇이 얼마나 남아 있었는지와 그 결과를 함께 보여 줌
UCLASS(Abstract)
class STREAMING24_API USleepReportEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//bStale은 자는 동안의 정산에서 새로운 것이 없어 시청자가 줄고 있었는지 여부
	void SetReport(const UChannelDefinition& Definition, const FSleepChannelReport& Report, bool bStale);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RevenueText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ViewersText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SubscribersText;

	//게이지가 없는 채널에서는 숨김
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GaugeText;

	//방송 사고 시간 또는 방송을 끄고 잔 사실
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BroadcastText;

	//정산 때 알릴 말. 없으면 숨김
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NoticeText;

	//놓친 이벤트가 없으면 숨김
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MissedText;

	UPROPERTY(EditDefaultsOnly, Category = "Sleep")
	EStreamUIColor NormalColor = EStreamUIColor::TextMuted;

	//방송 사고를 알리는 글 색
	UPROPERTY(EditDefaultsOnly, Category = "Sleep")
	EStreamUIColor AccidentColor = EStreamUIColor::Warning;
#pragma endregion

private:
#pragma region "Private Functions"
	static FText DescribeGauges(const UChannelDefinition& Definition, const FSleepChannelReport& Report);
	static FText DescribeBroadcast(const FSleepChannelReport& Report);
	static FText DescribeMissedEvents(const UChannelDefinition& Definition, const FSleepChannelReport& Report);
#pragma endregion
};
