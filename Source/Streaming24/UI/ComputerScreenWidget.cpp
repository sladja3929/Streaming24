// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ComputerScreenWidget.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "UI/PipMonitorWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogComputerScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogComputerScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//PageSwitcher의 자식 순서
	constexpr int32 ShopPage = 0;
	constexpr int32 ForecastPage = 1;
	constexpr int32 BroadcastPage = 2;
}

void UComputerScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ShopTab->OnClicked.AddDynamic(this, &UComputerScreenWidget::HandleShopClicked);
	ForecastTab->OnClicked.AddDynamic(this, &UComputerScreenWidget::HandleForecastClicked);
	MonitorTab->OnClicked.AddDynamic(this, &UComputerScreenWidget::HandleMonitorClicked);
	DefaultDimColor = Dim->GetBrushColor();
	DefaultPanelSize = FVector2D(PanelSize->GetWidthOverride(), PanelSize->GetHeightOverride());
	ShowPage(ShopPage);
}

void UComputerScreenWidget::ShowPage(int32 Index)
{
	const bool bMonitor = Index == BroadcastPage;
	const FVector2D Size = bMonitor ? MonitorPanelSize : DefaultPanelSize;
	PageSwitcher->SetActiveWidgetIndex(Index);
	PanelSize->SetWidthOverride(Size.X);
	PanelSize->SetHeightOverride(Size.Y);
	Dim->SetBrushColor(bMonitor ? FLinearColor::Black : DefaultDimColor);
	MonitorPage->SetShown(bMonitor);

	//열려 있는 페이지의 탭은 누를 수 없는 모양으로 표시
	ShopTab->SetIsEnabled(Index != ShopPage);
	ForecastTab->SetIsEnabled(Index != ForecastPage);
	MonitorTab->SetIsEnabled(!bMonitor);

	//누른 탭이 비활성으로 바뀌면 포커스를 잃어 닫기 키가 듣지 않으므로 화면으로 되돌림
	SetKeyboardFocus();
}

void UComputerScreenWidget::HandleShopClicked()
{
	ShowPage(ShopPage);
}

void UComputerScreenWidget::HandleForecastClicked()
{
	ShowPage(ForecastPage);
}

void UComputerScreenWidget::HandleMonitorClicked()
{
	ShowPage(BroadcastPage);
}
