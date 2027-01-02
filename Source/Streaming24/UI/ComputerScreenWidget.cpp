// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ComputerScreenWidget.h"
#include "Components/Border.h"
#include "Components/WidgetSwitcher.h"
#include "Data/ChannelDefinition.h"
#include "Engine/World.h"
#include "Interaction/StreamAction.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/ChannelNameDialogWidget.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/PipMonitorWidget.h"
#include "UI/ShopScreenWidget.h"
#include "UI/Theme/StreamUITheme.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogComputerScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogComputerScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ComputerScreen"

namespace
{
	//PageSwitcher의 자식 순서
	constexpr int32 ShopPageIndex = 0;
	constexpr int32 ForecastPageIndex = 1;
	constexpr int32 BroadcastPageIndex = 2;

	FLinearColor GetPageColor(int32 Index)
	{
		const UStreamUITheme& Theme = *UStreamUITheme::Get();

		switch (Index)
		{
		case ShopPageIndex:
			return Theme.ShopBackground;
		case ForecastPageIndex:
			return Theme.ForecastBackground;
		default:
			return FLinearColor::Black;
		}
	}
}

void UComputerScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ShopTab->OnClicked.AddUObject(this, &UComputerScreenWidget::ShowPage, ShopPageIndex);
	ForecastTab->OnClicked.AddUObject(this, &UComputerScreenWidget::ShowPage, ForecastPageIndex);
	MonitorTab->OnClicked.AddUObject(this, &UComputerScreenWidget::ShowPage, BroadcastPageIndex);
	MonitorPage->OnVideoVisibleChanged.BindUObject(this, &UComputerScreenWidget::HandleVideoVisibleChanged);
	MonitorPage->OnFocusReleased.BindUObject(this, &UComputerScreenWidget::TakeFocus);
	MonitorPage->OnProfileRequested.BindUObject(this, &UComputerScreenWidget::AskProfileToEdit);
	NameDialog->OnClosed.BindUObject(this, &UComputerScreenWidget::TakeFocus);
	ShowPage(ShopPageIndex);
}

FReply UComputerScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	//글 칸은 Escape를 받으면 포커스만 놓으므로, 한 번에 이름 창이 닫히도록 먼저 받음
	if (NameDialog->IsOpen() && InKeyEvent.GetKey() == EKeys::Escape)
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}

	//채널을 만들며 글을 쓰던 중이면 쓰기만 멈추고, 한 번 더 눌러야 화면이 닫힘
	if (MonitorPage->IsTyping() && InKeyEvent.GetKey() == EKeys::Escape)
	{
		TakeFocus();
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UComputerScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if ((NameDialog->IsOpen() || MonitorPage->IsTyping()) && InKeyEvent.GetKey() != EKeys::Escape && CloseKeys.Contains(InKeyEvent.GetKey()))
	{
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UComputerScreenWidget::RequestClose()
{
	if (NameDialog->IsOpen())
	{
		NameDialog->Close();
	}
	else if (!MonitorPage->CloseDialog())
	{
		Super::RequestClose();
	}
}

void UComputerScreenWidget::ShowPage(int32 Index)
{
	NameDialog->Close();
	PageSwitcher->SetActiveWidgetIndex(Index);
	//접으면서 영상이 사라졌다는 알림이 오므로 배경을 정하기 전에 호출
	MonitorPage->SetShown(Index == BroadcastPageIndex);
	Dim->SetBrushColor(GetPageColor(Index));

	//열려 있는 페이지의 탭은 고른 모양으로 표시
	ShopTab->SetButtonStyle(Index == ShopPageIndex ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	ForecastTab->SetButtonStyle(Index == ForecastPageIndex ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	MonitorTab->SetButtonStyle(Index == BroadcastPageIndex ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);

	if (UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>(); Progress && Index == ForecastPageIndex)
	{
		Progress->RecordAction(StreamAction::ViewForecast);
	}

	TakeFocus();
}

void UComputerScreenWidget::HandleVideoVisibleChanged(bool bVisible)
{
	Dim->SetBrushColor(bVisible ? FLinearColor::Transparent : FLinearColor::Black);
}

void UComputerScreenWidget::AskProfileToEdit(const UChannelDefinition& Definition)
{
	const UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	if (const FChannelState* State = Progress ? Progress->FindChannel(Definition.ChannelId) : nullptr)
	{
		NameDialog->Open(Definition, State, LOCTEXT("ProfileTitle", "채널 설정"),
			LOCTEXT("ProfileBody", "방송 제목과 아이콘은 언제든 바꿀 수 있습니다. 제목을 비워 두면 기본 제목을 씁니다."), LOCTEXT("ProfileAction", "저장하기"), false,
			UChannelNameDialogWidget::FOnNamed::CreateUObject(this, &UComputerScreenWidget::SaveProfile, Definition.ChannelId));
	}
}

FText UComputerScreenWidget::SaveProfile(const FString& Name, const FString& Title, const FChannelIcon& Icon, FName ChannelId)
{
	UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	if (!Progress || !Progress->SetChannelProfile(ChannelId, Title, Icon))
	{
		return LOCTEXT("ProfileFailed", "지금은 채널 설정을 바꿀 수 없습니다");
	}

	return FText::GetEmpty();
}

void UComputerScreenWidget::TakeFocus()
{
	SetKeyboardFocus();
}

#undef LOCTEXT_NAMESPACE
