// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipScreenWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastViewSubsystem.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/ChannelStation.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/PipChannelEntryWidget.h"
#include "UI/PipGaugeWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "PipScreen"

void UPipScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	//짧은 순간을 잡는 조작이므로 떼는 순간이 아니라 누르는 순간에 반응
	ViewButton->SetClickMethod(EButtonClickMethod::MouseDown);
	ViewButton->OnClicked.AddDynamic(this, &UPipScreenWidget::HandleViewClicked);
}

void UPipScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();
	View = GetWorld()->GetSubsystem<UBroadcastViewSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	ShowMessage(FText::GetEmpty());

	if (!Simulation || !View || !Progress)
	{
		return;
	}

	Progress->OnChannelOpened.RemoveAll(this);
	Progress->OnChannelOpened.AddUObject(this, &UPipScreenWidget::HandleChannelOpened);
	Progress->OnProgressLoaded.RemoveAll(this);
	Progress->OnProgressLoaded.AddUObject(this, &UPipScreenWidget::RebuildChannels);
	View->Open();
	BroadcastImage->SetBrushResourceObject(View->GetRenderTarget());
	RebuildChannels();
}

void UPipScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	RefreshValues();

	if (MessageRemaining > 0.f)
	{
		MessageRemaining -= InDeltaTime;

		if (MessageRemaining <= 0.f)
		{
			ShowMessage(FText::GetEmpty());
		}
	}
}

FReply UPipScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	//여는 키(Tab)를 포커스가 있는 버튼이 포커스 이동으로 쓰기 전에 닫기 키로 받음
	if (CloseKeys.Contains(InKeyEvent.GetKey()))
	{
		return NativeOnKeyDown(InGeometry, InKeyEvent);
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UPipScreenWidget::RebuildChannels()
{
	View->EnsureViewedChannel();
	ChannelList->ClearChildren();
	ChannelEntries.Reset();

	if (!ChannelEntryClass)
	{
		DEBUG_LOG(TEXT("ChannelEntryClass가 없어 채널 목록을 만들지 않음: %s"), *GetNameSafe(this));
	}

	for (const FChannelState& Channel : Progress->GetChannels())
	{
		const AChannelStation* Station = Simulation->FindStation(Channel.ChannelId);
		UPipChannelEntryWidget* Entry = Station && ChannelEntryClass ? CreateWidget<UPipChannelEntryWidget>(this, ChannelEntryClass) : nullptr;

		if (!Entry)
		{
			continue;
		}

		Entry->SetChannel(Channel.ChannelId, Station->GetDefinition()->DisplayName);
		Entry->OnSelected.BindUObject(this, &UPipScreenWidget::HandleChannelSelected);
		ChannelList->AddChild(Entry);
		ChannelEntries.Add(Entry);
	}

	RefreshViewedChannel();
}

void UPipScreenWidget::RefreshViewedChannel()
{
	const AChannelStation* Station = View->GetViewedStation();
	const UChannelDefinition* Definition = Station ? Station->GetDefinition() : nullptr;

	for (UPipChannelEntryWidget* Entry : ChannelEntries)
	{
		Entry->SetSelected(Definition && Entry->GetChannelId() == Definition->ChannelId);
	}

	GaugeList->ClearChildren();
	Gauges.Reset();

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

	RefreshValues();
	//누른 버튼이 비활성으로 바뀌면 포커스를 잃어 닫기 키가 듣지 않으므로 화면으로 되돌림
	SetKeyboardFocus();
}

void UPipScreenWidget::RefreshValues()
{
	const bool bHasPicture = View && View->HasPicture();
	BroadcastImage->SetVisibility(bHasPicture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	const AChannelStation* Station = View ? View->GetViewedStation() : nullptr;
	const FChannelState* State = Station ? Progress->FindChannel(Station->GetDefinition()->ChannelId) : nullptr;
	const EBroadcastState BroadcastState = State ? State->BroadcastState : EBroadcastState::Offline;
	StatusText->SetText(StaticEnum<EBroadcastState>()->GetDisplayNameTextByValue(static_cast<int64>(BroadcastState)));

	if (OfflineOverlay)
	{
		OfflineOverlay->SetVisibility(BroadcastState == EBroadcastState::Offline ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (!State)
	{
		if (ViewersText)
		{
			ViewersText->SetText(FText::GetEmpty());
		}

		if (ClipCountText)
		{
			ClipCountText->SetText(FText::GetEmpty());
		}

		return;
	}

	for (int32 Index = 0; Index < FMath::Min(Gauges.Num(), State->Gauges.Num()); ++Index)
	{
		Gauges[Index]->SetRatio(State->Gauges[Index]);
	}

	if (ViewersText)
	{
		ViewersText->SetText(FText::Format(LOCTEXT("Viewers", "시청자 {0}명"), FText::AsNumber(FMath::RoundToInt64(State->Viewers))));
	}

	if (ClipCountText)
	{
		int32 Total = 0;

		for (const TPair<FName, int32>& Clip : State->ClipCounts)
		{
			Total += Clip.Value;
		}

		ClipCountText->SetText(FText::Format(LOCTEXT("ClipCount", "저장한 클립 {0}개"), Total));
	}
}

void UPipScreenWidget::ShowMessage(const FText& Message)
{
	MessageRemaining = Message.IsEmpty() ? 0.f : MessageSeconds;

	if (MessageText)
	{
		MessageText->SetText(Message);
		MessageText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}
}

void UPipScreenWidget::HandleChannelOpened(FName ChannelId)
{
	RebuildChannels();
}

void UPipScreenWidget::HandleChannelSelected(FName ChannelId)
{
	View->ViewChannel(ChannelId);
	ShowMessage(FText::GetEmpty());
	RefreshViewedChannel();
}

void UPipScreenWidget::HandleViewClicked()
{
	const AChannelStation* Station = View ? View->GetViewedStation() : nullptr;

	if (!Station)
	{
		return;
	}

	switch (Simulation->SaveClip(Station->GetDefinition()->ChannelId))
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
	default:
		break;
	}
}

void UPipScreenWidget::NativeDestruct()
{
	if (Progress)
	{
		Progress->OnChannelOpened.RemoveAll(this);
		Progress->OnProgressLoaded.RemoveAll(this);
	}

	//렌더 타깃을 놓은 뒤 닫아야 사라진 텍스처를 그리지 않음
	BroadcastImage->SetBrushResourceObject(nullptr);

	if (View)
	{
		View->Close();
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
