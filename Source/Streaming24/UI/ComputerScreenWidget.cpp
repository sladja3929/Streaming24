// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ComputerScreenWidget.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/World.h"
#include "Interaction/StreamAction.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/Menu/MenuButtonWidget.h"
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

	ShopTab->OnClicked.AddUObject(this, &UComputerScreenWidget::ShowPage, ShopPage);
	ForecastTab->OnClicked.AddUObject(this, &UComputerScreenWidget::ShowPage, ForecastPage);
	MonitorTab->OnClicked.AddUObject(this, &UComputerScreenWidget::ShowPage, BroadcastPage);
	DefaultDimColor = Dim->GetBrushColor();
	DefaultPanelSize = FVector2D(PanelSize->GetWidthOverride(), PanelSize->GetHeightOverride());
	ShowPage(ShopPage);
}

void UComputerScreenWidget::RequestClose()
{
	if (!MonitorPage->CloseDialog())
	{
		Super::RequestClose();
	}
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

	//열려 있는 페이지의 탭은 고른 모양으로 표시
	ShopTab->SetButtonStyle(Index == ShopPage ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	ForecastTab->SetButtonStyle(Index == ForecastPage ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	MonitorTab->SetButtonStyle(bMonitor ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);

	if (UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>(); Progress && Index == ForecastPage)
	{
		Progress->RecordAction(StreamAction::ViewForecast);
	}

	//닫기 키가 계속 듣도록 포커스를 화면에 둠
	SetKeyboardFocus();
}
