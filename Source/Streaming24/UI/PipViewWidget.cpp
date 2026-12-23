// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipViewWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastViewSubsystem.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/ChannelStation.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/PipGaugeWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipViewWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipViewWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "PipView"

void UPipViewWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();
	View = GetWorld()->GetSubsystem<UBroadcastViewSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	//짧은 순간을 잡는 조작이므로 떼는 순간이 아니라 누르는 순간에 반응
	ViewButton->SetClickMethod(EButtonClickMethod::MouseDown);
	ViewButton->OnClicked.AddDynamic(this, &UPipViewWidget::HandleClicked);
	ViewButton->OnHovered.AddDynamic(this, &UPipViewWidget::HandleHovered);
	SetHighlighted(false);
	ShowMessage(FText::GetEmpty());
}

void UPipViewWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	Refresh();

	if (MessageRemaining > 0.f)
	{
		MessageRemaining -= InDeltaTime;

		if (MessageRemaining <= 0.f)
		{
			ShowMessage(FText::GetEmpty());
		}
	}
}

void UPipViewWidget::SetChannel(FName InChannelId)
{
	ChannelId = InChannelId;
	ShowMessage(FText::GetEmpty());

	const AChannelStation* Station = Simulation ? Simulation->FindStation(ChannelId) : nullptr;
	const UChannelDefinition* Definition = Station ? Station->GetDefinition() : nullptr;
	NameText->SetText(Definition ? Definition->DisplayName : LOCTEXT("NoChannel", "채널 없음"));
	Gauges.Reset();

	if (GaugeList)
	{
		GaugeList->ClearChildren();

		if (Definition && GaugeClass)
		{
			for (const FChannelGaugeDefinition& GaugeDefinition : Definition->Gauges)
			{
				if (UPipGaugeWidget* Gauge = CreateWidget<UPipGaugeWidget>(this, GaugeClass))
				{
					Gauge->SetGaugeName(GaugeDefinition.DisplayName);
					GaugeList->AddChild(Gauge);
					Gauges.Add(Gauge);
				}
			}
		}
	}

	Refresh();
}

void UPipViewWidget::SetViewWidth(float Width)
{
	ViewSize->SetWidthOverride(Width);
	ViewSize->SetHeightOverride(Width * 9.f / 16.f);
}

void UPipViewWidget::SetHighlighted(bool bHighlighted)
{
	if (HighlightMark)
	{
		HighlightMark->SetVisibility(bHighlighted ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void UPipViewWidget::Refresh()
{
	UTexture* Picture = View ? View->GetPicture(ChannelId) : nullptr;

	if (BroadcastImage->GetBrush().GetResourceObject() != Picture)
	{
		BroadcastImage->SetBrushResourceObject(Picture);
	}

	BroadcastImage->SetVisibility(Picture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	const FChannelState* State = Progress ? Progress->FindChannel(ChannelId) : nullptr;
	const EBroadcastState BroadcastState = State ? State->BroadcastState : EBroadcastState::Offline;
	StatusText->SetText(StaticEnum<EBroadcastState>()->GetDisplayNameTextByValue(static_cast<int64>(BroadcastState)));

	if (OfflineOverlay)
	{
		OfflineOverlay->SetVisibility(BroadcastState == EBroadcastState::Offline ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (ViewersText)
	{
		ViewersText->SetText(State ? FText::Format(LOCTEXT("Viewers", "시청자 {0}명"), FText::AsNumber(FMath::RoundToInt64(State->Viewers))) : FText::GetEmpty());
	}

	if (ClipCountText)
	{
		int32 Total = 0;

		if (State)
		{
			for (const TPair<FName, int32>& Clip : State->ClipCounts)
			{
				Total += Clip.Value;
			}
		}

		ClipCountText->SetText(State ? FText::Format(LOCTEXT("ClipCount", "클립 {0}개"), Total) : FText::GetEmpty());
	}

	if (State)
	{
		for (int32 Index = 0; Index < FMath::Min(Gauges.Num(), State->Gauges.Num()); ++Index)
		{
			Gauges[Index]->SetRatio(State->Gauges[Index]);
		}
	}
}

EClipResult UPipViewWidget::SaveClip()
{
	return Simulation ? Simulation->SaveClip(ChannelId) : EClipResult::NoEvent;
}

void UPipViewWidget::ShowClipResult(EClipResult Result)
{
	switch (Result)
	{
	case EClipResult::Saved:
		ShowMessage(LOCTEXT("Saved", "클립을 저장했습니다"));
		break;
	case EClipResult::AlreadySaved:
		ShowMessage(LOCTEXT("AlreadySaved", "이미 저장한 장면입니다"));
		break;
	case EClipResult::NoEvent:
		ShowMessage(LOCTEXT("NoEvent", "담을 장면이 없습니다"));
		break;
	case EClipResult::Offline:
		//꺼진 화면을 덮는 안내가 이미 이유를 보여 줌
		break;
	}
}

void UPipViewWidget::ShowMessage(const FText& Message)
{
	MessageRemaining = Message.IsEmpty() ? 0.f : MessageSeconds;

	if (MessageText)
	{
		MessageText->SetText(Message);
		MessageText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}
}

void UPipViewWidget::HandleClicked()
{
	ShowClipResult(SaveClip());
}

void UPipViewWidget::HandleHovered()
{
	OnViewHovered.ExecuteIfBound(ChannelId);
}

#undef LOCTEXT_NAMESPACE
