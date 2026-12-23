// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "PipScreenWidget.generated.h"

class UBroadcastSimSubsystem;
class UBroadcastViewSubsystem;
class UImage;
class UPanelWidget;
class UPipChannelEntryWidget;
class UPipGaugeWidget;
class UStreamProgressSubsystem;
class UTextBlock;

//방송 화면(PIP). 방송 카메라의 화면·게이지·상태를 보여 주고, 화면을 누르면 진행 중인 이벤트를 클립으로 저장
//이벤트가 나타난 것은 글이나 표시로 알리지 않음. 화면을 보고 알아채는 것이 놀이이므로 결과만 알림
UCLASS(Abstract)
class STREAMING24_API UPipScreenWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	TSubclassOf<UPipChannelEntryWidget> ChannelEntryClass;

	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	TSubclassOf<UPipGaugeWidget> GaugeClass;

	//클립 결과 안내가 떠 있는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Pip", meta = (ClampMin = "0", Units = "s"))
	float MessageSeconds = 2.5f;

	//방송 카메라 화면
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> BroadcastImage;

	//방송 화면 전체를 덮는 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ViewButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChannelList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> GaugeList;

	//오프라인·방송 중·방송 사고
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ViewersText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ClipCountText;

	//클립 결과 안내
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MessageText;

	//카메라가 꺼져 있을 때 화면 대신 보이는 위젯
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> OfflineOverlay;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	UPROPERTY(Transient)
	TObjectPtr<UBroadcastViewSubsystem> View;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPipChannelEntryWidget>> ChannelEntries;

	//게이지 정의 순서와 같음
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPipGaugeWidget>> Gauges;

	float MessageRemaining = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void RebuildChannels();

	//보는 채널에 맞춰 선택 표시와 게이지 목록을 다시 만듦
	void RefreshViewedChannel();

	void RefreshValues();

	void ShowMessage(const FText& Message);

	void HandleChannelOpened(FName ChannelId);
	void HandleChannelSelected(FName ChannelId);

	UFUNCTION()
	void HandleViewClicked();
#pragma endregion
};
