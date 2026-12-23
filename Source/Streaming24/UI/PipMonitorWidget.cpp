// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipMonitorWidget.h"
#include "Broadcast/BroadcastViewSubsystem.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/PipViewWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipMonitorWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipMonitorWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UPipMonitorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	View = GetWorld()->GetSubsystem<UBroadcastViewSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	if (Progress)
	{
		Progress->OnChannelOpened.AddUObject(this, &UPipMonitorWidget::HandleChannelOpened);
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
		View->Release(*this);
	}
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
}

void UPipMonitorWidget::HandleViewHovered(FName ChannelId)
{
	View->SetFocusedChannel(ChannelId);

	for (UPipViewWidget* Each : Views)
	{
		Each->SetHighlighted(Each->GetChannelId() == ChannelId);
	}
}

void UPipMonitorWidget::HandleChannelOpened(FName ChannelId)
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
		Progress->OnProgressLoaded.RemoveAll(this);
	}

	Super::NativeDestruct();
}
