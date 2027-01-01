// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipMonitorWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastViewSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Components/PanelWidget.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Data/ChannelDefinition.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/Menu/ConfirmDialogWidget.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/PipViewWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipMonitorWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipMonitorWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "PipMonitorWidget"

namespace
{
	constexpr float ChannelButtonSpacing = 12.f;
}

void UPipMonitorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	View = GetWorld()->GetSubsystem<UBroadcastViewSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	if (Progress)
	{
		Progress->OnChannelOpened.AddUObject(this, &UPipMonitorWidget::HandleChannelChanged);
		Progress->OnChannelClosed.AddUObject(this, &UPipMonitorWidget::HandleChannelChanged);
		Progress->OnProgressLoaded.AddUObject(this, &UPipMonitorWidget::HandleProgressLoaded);
	}
}

void UPipMonitorWidget::SetShown(bool bInShown)
{
	if (!View || !Progress || bShown == bInShown)
	{
		return;
	}

	bShown = bInShown;

	if (bShown)
	{
		Rebuild();
	}
	else
	{
		ConfirmDialog->Close();
		View->Release(*this);
	}
}

bool UPipMonitorWidget::CloseDialog()
{
	const bool bWasOpen = ConfirmDialog->IsOpen();
	ConfirmDialog->Close();
	return bWasOpen;
}

void UPipMonitorWidget::Rebuild()
{
	const TArray<FName> Channels = View->GetOpenedChannels();
	const int32 Columns = FMath::Max(FMath::CeilToInt32(FMath::Sqrt(static_cast<float>(Channels.Num()))), 1);
	const int32 Rows = FMath::Max(FMath::DivideAndRoundUp(Channels.Num(), Columns), 1);
	const double ViewWidth = FMath::Min(GridSize.X / Columns - CellPadding.X, (GridSize.Y / Rows - CellPadding.Y) * 16.0 / 9.0);
	ViewGrid->ClearChildren();
	Views.Reset();

	if (!ViewClass)
	{
		DEBUG_LOG(TEXT("ViewClass가 없어 화면을 만들지 않음: %s"), *GetNameSafe(this));
	}

	for (int32 Index = 0; ViewClass && Index < Channels.Num(); ++Index)
	{
		if (UPipViewWidget* NewView = CreateWidget<UPipViewWidget>(this, ViewClass))
		{
			NewView->SetViewWidth(FMath::Max(static_cast<float>(ViewWidth), 100.f));
			NewView->SetChannel(Channels[Index]);
			NewView->OnViewHovered.BindUObject(this, &UPipMonitorWidget::HandleViewHovered);
			ViewGrid->AddChildToUniformGrid(NewView, Index / Columns, Index % Columns);
			Views.Add(NewView);
		}
	}

	View->Watch(*this, Channels);
	View->SetWorldViewCovered(*this, true);
	HandleViewHovered(Channels.IsEmpty() ? NAME_None : Channels[0]);
	RebuildChannelButtons();
}

void UPipMonitorWidget::RebuildChannelButtons()
{
	//묻던 채널의 상태가 바뀌었을 수 있음
	ConfirmDialog->Close();
	ChannelButtons->ClearChildren();
	const UBroadcastSimSubsystem* Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();

	if (!ChannelButtonClass || !Simulation)
	{
		DEBUG_LOG(TEXT("ChannelButtonClass가 없어 폐쇄·다시 열기 버튼을 만들지 않음: %s"), *GetNameSafe(this));
		return;
	}

	const auto AddButton = [this, Simulation](FName ChannelId, const FText& Format, EStreamButtonStyle ButtonStyle, void (UPipMonitorWidget::*Handler)(FName))
	{
		const AChannelStation* Station = Simulation->FindStation(ChannelId);
		UMenuButtonWidget* Button = Station ? CreateWidget<UMenuButtonWidget>(this, ChannelButtonClass) : nullptr;

		if (Button)
		{
			Button->SetLabel(FText::Format(Format, Station->GetDefinition()->DisplayName));
			Button->SetButtonStyle(ButtonStyle);
			Button->SetPadding(FMargin(ChannelButtonSpacing, 0.f, 0.f, 0.f));
			Button->OnClicked.AddUObject(this, Handler, ChannelId);
			ChannelButtons->AddChild(Button);
		}
	};

	for (const FChannelState& Channel : Progress->GetClosedChannels())
	{
		AddButton(Channel.ChannelId, LOCTEXT("Reopen", "{0} 채널 다시 열기"), EStreamButtonStyle::Primary, &UPipMonitorWidget::ReopenChannel);
	}

	if (Progress->CanCloseChannels())
	{
		for (const FChannelState& Channel : Progress->GetChannels())
		{
			AddButton(Channel.ChannelId, LOCTEXT("Close", "{0} 채널 폐쇄"), EStreamButtonStyle::Secondary, &UPipMonitorWidget::AskClose);
		}
	}
}

void UPipMonitorWidget::AskClose(FName ChannelId)
{
	if (const AChannelStation* Station = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>()->FindStation(ChannelId))
	{
		ConfirmDialog->Open(FText::Format(LOCTEXT("CloseTitle", "{0} 채널을 폐쇄할까요?"), Station->GetDefinition()->DisplayName),
			LOCTEXT("CloseBody", "구독자와 시청자를 모두 잃고 방송이 끝납니다. 장비와 재고는 남습니다.\n다시 열면 구독자 0명부터 시작하지만, 새 채널로 소개되어 처음 며칠은 시청자가 더 들어옵니다. 처음 열었을 때만큼은 아닙니다."),
			LOCTEXT("CloseAction", "폐쇄하기"), FSimpleDelegate::CreateUObject(this, &UPipMonitorWidget::CloseChannel, ChannelId));
	}
}

void UPipMonitorWidget::CloseChannel(FName ChannelId)
{
	//폐쇄 알림을 받아 화면과 버튼을 다시 만듦
	Progress->CloseChannel(ChannelId);
}

void UPipMonitorWidget::ReopenChannel(FName ChannelId)
{
	if (const AChannelStation* Station = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>()->FindStation(ChannelId))
	{
		Progress->ReopenChannel(*Station->GetDefinition());
	}
}

void UPipMonitorWidget::HandleViewHovered(FName ChannelId)
{
	View->SetFocusedChannel(ChannelId);

	for (UPipViewWidget* Each : Views)
	{
		Each->SetHighlighted(Each->GetChannelId() == ChannelId);
	}
}

void UPipMonitorWidget::HandleChannelChanged(FName ChannelId)
{
	HandleProgressLoaded();
}

void UPipMonitorWidget::HandleProgressLoaded()
{
	if (bShown)
	{
		Rebuild();
	}
}

void UPipMonitorWidget::NativeDestruct()
{
	SetShown(false);

	if (Progress)
	{
		Progress->OnChannelOpened.RemoveAll(this);
		Progress->OnChannelClosed.RemoveAll(this);
		Progress->OnProgressLoaded.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
