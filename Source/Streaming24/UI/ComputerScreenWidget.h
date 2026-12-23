// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "ComputerScreenWidget.generated.h"

class UBorder;
class UButton;
class UPipMonitorWidget;
class USizeBox;
class UWidgetSwitcher;

//PC 화면. 위쪽 탭으로 상점·일기예보·방송 화면을 오감. 페이지 내용은 PageSwitcher의 자식 순서대로 WBP에서 배치
UCLASS(Abstract)
class STREAMING24_API UComputerScreenWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> PageSwitcher;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ShopTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ForecastTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MonitorTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPipMonitorWidget> MonitorPage;

	//게임 화면을 덮는 배경. 방송 화면 페이지에서는 본 화면을 그리지 않으므로 불투명하게 바꿈
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Dim;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> PanelSize;

	//방송 화면 페이지를 펼쳤을 때의 창 크기. 다른 페이지는 WBP에 지정한 크기
	UPROPERTY(EditDefaultsOnly, Category = "Screen")
	FVector2D MonitorPanelSize = FVector2D(1680.0, 980.0);
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//WBP에 지정한 배경색과 창 크기
	FLinearColor DefaultDimColor;

	FVector2D DefaultPanelSize = FVector2D::ZeroVector;
#pragma endregion

#pragma region "Private Functions"
	void ShowPage(int32 Index);

	UFUNCTION()
	void HandleShopClicked();

	UFUNCTION()
	void HandleForecastClicked();

	UFUNCTION()
	void HandleMonitorClicked();
#pragma endregion
};
