// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "SleepScreenWidget.generated.h"

class UPanelWidget;
class USleepReportEntryWidget;
class USleepSubsystem;
class UTextBlock;
struct FSleepReport;

//자는 동안에는 흐르는 시각을, 깨어나면 수면 리포트를 보여 주는 화면. 리포트가 나오기 전에는 닫을 수 없음
UCLASS(Abstract)
class STREAMING24_API USleepScreenWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Sleep")
	TSubclassOf<USleepReportEntryWidget> EntryClass;

	//자는 동안의 게임 시각
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SleepClockText;

	//리포트 전체를 담은 위젯
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ReportPanel;

	//잔 시간
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PeriodText;

	//모든 채널의 수익 합계
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TotalText;

	//자는 동안 이루어진 하루 정산. 없었으면 숨김
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SettlementText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WeatherText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChannelList;

	//자동 저장 결과
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SaveText;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void RequestClose() override;
	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<USleepSubsystem> Sleep;
#pragma endregion

#pragma region "Private Functions"
	void ShowReport();

	static FText DescribeSettlement(const FSleepReport& Report);

	static FText DescribeWeathers(const FSleepReport& Report);
#pragma endregion
};
