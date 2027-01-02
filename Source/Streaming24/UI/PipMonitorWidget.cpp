// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipMonitorWidget.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastViewSubsystem.h"
#include "Broadcast/ClipEvents.h"
#include "Broadcast/LiveChatSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "Progress/ChannelTrend.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/BroadcastBadgeWidget.h"
#include "UI/ChannelAnalyticsWidget.h"
#include "UI/ChannelCreatePageWidget.h"
#include "UI/ChannelTabWidget.h"
#include "UI/ChatLineWidget.h"
#include "UI/Menu/ConfirmDialogWidget.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/PipViewWidget.h"
#include "UI/Theme/ThemeWidgets.h"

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
	//글과 버튼을 갱신하는 간격(초). 영상과 채팅은 매 프레임 갱신
	constexpr float RefreshInterval = 0.25f;

	//맨 아래에서 이만큼(px) 안이면 새 채팅을 따라 내려감. 위로 올려 읽는 중이면 그대로 둠
	constexpr float ChatFollowDistance = 8.f;

	//위로 올려 읽는 동안 더 쌓아 두는 줄 수. 바로 지우면 읽던 글이 밀려 올라감
	constexpr int32 ChatReadingExtraLines = 120;

	void SetShownText(UTextBlock& TextBlock, const FText& Text)
	{
		TextBlock.SetText(Text);
		TextBlock.SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	FText FormatCount(double Count)
	{
		return FText::AsNumber(FMath::RoundToInt64(Count));
	}

	int32 CountClips(const FChannelState& State)
	{
		int32 Total = 0;

		for (const TPair<FName, int32>& Clip : State.ClipCounts)
		{
			Total += Clip.Value;
		}

		return Total;
	}
}

void UPipMonitorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	const UWorld* World = GetWorld();
	Simulation = World->GetSubsystem<UBroadcastSimSubsystem>();
	View = World->GetSubsystem<UBroadcastViewSubsystem>();
	Progress = World->GetSubsystem<UStreamProgressSubsystem>();
	Chat = World->GetSubsystem<ULiveChatSubsystem>();
	Clock = World->GetSubsystem<UGameClockSubsystem>();

	//짧은 순간을 잡는 조작이므로 떼는 순간이 아니라 누르는 순간에 반응
	VideoButton->SetClickMethod(EButtonClickMethod::MouseDown);
	VideoButton->OnClicked.AddDynamic(this, &UPipMonitorWidget::HandleVideoClicked);
	ChatList->OnUserScrolled.AddDynamic(this, &UPipMonitorWidget::HandleChatScrolled);
	CreatePage->OnOpened.BindUObject(this, &UPipMonitorWidget::HandleCreated);
	BroadcastButton->OnClicked.AddUObject(this, &UPipMonitorWidget::HandleBroadcast);
	CloseButton->OnClicked.AddUObject(this, &UPipMonitorWidget::HandleClose);
	ProfileButton->OnClicked.AddUObject(this, &UPipMonitorWidget::HandleProfileClicked);
	WatchButton->OnClicked.AddUObject(this, &UPipMonitorWidget::SetAnalytics, false);
	AnalyticsButton->OnClicked.AddUObject(this, &UPipMonitorWidget::SetAnalytics, true);
	ShowClipMessage(FText::GetEmpty());

	if (Progress)
	{
		Progress->OnChannelOpened.AddUObject(this, &UPipMonitorWidget::HandleChannelChanged);
		Progress->OnChannelClosed.AddUObject(this, &UPipMonitorWidget::HandleChannelChanged);
		Progress->OnChannelProfileChanged.AddUObject(this, &UPipMonitorWidget::HandleProfileChanged);
		Progress->OnProgressLoaded.AddUObject(this, &UPipMonitorWidget::HandleProgressLoaded);
	}
}

void UPipMonitorWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bShown)
	{
		return;
	}

	//분석 화면과 채널 만들기 페이지에서는 가려진 영상을 그리지 않음
	if (IsAnalyticsShown() || !Progress->FindChannel(ChannelId))
	{
		LoadRemaining = VideoLoadSeconds;
		SetVideoVisible(false);
		View->HideFromMainView(*this);
	}
	else
	{
		UpdateVideo(InDeltaTime);
		UpdateChat();
	}

	RefreshRemaining -= InDeltaTime;

	if (RefreshRemaining <= 0.f)
	{
		Refresh();
	}

	if (ClipMessageRemaining > 0.f)
	{
		ClipMessageRemaining -= InDeltaTime;

		if (ClipMessageRemaining <= 0.f)
		{
			ShowClipMessage(FText::GetEmpty());
		}
	}
}

void UPipMonitorWidget::SetShown(bool bInShown)
{
	//게임 월드가 아니면 서브시스템이 없음(디자이너 미리보기)
	if (!Simulation || !View || !Progress || !Chat || !Clock || bShown == bInShown)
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
		SetVideoVisible(false);
		View->HideFromMainView(*this);
	}
}

bool UPipMonitorWidget::IsTyping() const
{
	return CreatePage->IsTyping();
}

bool UPipMonitorWidget::CloseDialog()
{
	const bool bWasOpen = ConfirmDialog->IsOpen();
	ConfirmDialog->Close();
	return bWasOpen;
}

void UPipMonitorWidget::Rebuild()
{
	TArray<const AChannelStation*> Stations;

	for (const AChannelStation* Station : Simulation->GetStations())
	{
		Stations.Add(Station);
	}

	//개설·폐쇄로 탭 자리가 바뀌지 않도록 진행 상태가 아니라 정의로만 정렬
	Stations.Sort([](const AChannelStation& Left, const AChannelStation& Right)
	{
		const UChannelDefinition& A = *Left.GetDefinition();
		const UChannelDefinition& B = *Right.GetDefinition();
		return A.bOpenAtNewGame != B.bOpenAtNewGame ? A.bOpenAtNewGame : A.ChannelId.LexicalLess(B.ChannelId);
	});

	ChannelTabs->ClearChildren();
	Tabs.Reset();

	if (!TabClass)
	{
		DEBUG_LOG(TEXT("TabClass가 없어 채널 탭을 만들지 않음: %s"), *GetNameSafe(this));
	}

	for (const AChannelStation* Station : Stations)
	{
		if (UChannelTabWidget* Tab = TabClass ? CreateWidget<UChannelTabWidget>(this, TabClass) : nullptr)
		{
			const UChannelDefinition& Definition = *Station->GetDefinition();
			Tab->SetChannel(Definition.ChannelId);
			Tab->OnClicked.BindUObject(this, &UPipMonitorWidget::SelectChannel, Definition.ChannelId);
			ChannelTabs->AddChild(Tab);
			Tabs.Add(Tab);
		}
	}

	const FName LastChannelId = View->GetLastPCChannel();
	SelectChannel(Simulation->FindStation(LastChannelId) ? LastChannelId : Stations.IsEmpty() ? FName() : Stations[0]->GetDefinition()->ChannelId);
}

void UPipMonitorWidget::SelectChannel(FName InChannelId)
{
	//묻던 채널과 달라짐
	ConfirmDialog->Close();
	ChannelId = InChannelId;
	View->SetLastPCChannel(ChannelId);
	LoadRemaining = VideoLoadSeconds;
	ShowClipMessage(FText::GetEmpty());
	ClearChat();

	for (UChannelTabWidget* Tab : Tabs)
	{
		Tab->SetSelected(Tab->GetChannelId() == ChannelId);
	}

	RefreshProfiles();
	Refresh();
}

void UPipMonitorWidget::RefreshProfiles()
{
	for (UChannelTabWidget* Tab : Tabs)
	{
		const AChannelStation* Station = Simulation->FindStation(Tab->GetChannelId());

		if (Station && Progress->FindChannel(Tab->GetChannelId()))
		{
			Tab->SetProfile(Progress->GetChannelName(*Station->GetDefinition()), Progress->GetChannelIcon(Tab->GetChannelId()));
		}
	}

	if (const UChannelDefinition* Definition = FindDefinition())
	{
		TitleText->SetText(Progress->GetBroadcastTitle(*Definition));
		ChannelNameText->SetText(Progress->GetChannelName(*Definition));
		ChannelIcon->SetChannelIcon(ChannelId, Progress->GetChannelIcon(ChannelId));
	}
}

const AChannelStation* UPipMonitorWidget::FindStation() const
{
	return Simulation->FindStation(ChannelId);
}

const UChannelDefinition* UPipMonitorWidget::FindDefinition() const
{
	const AChannelStation* Station = FindStation();
	return Station ? Station->GetDefinition() : nullptr;
}

bool UPipMonitorWidget::IsAnalyticsShown() const
{
	return bWantsAnalytics && Progress->FindChannel(ChannelId);
}

void UPipMonitorWidget::SetAnalytics(bool bAnalytics)
{
	bWantsAnalytics = bAnalytics;
	ShowClipMessage(FText::GetEmpty());
	Refresh();
}

void UPipMonitorWidget::UpdateVideo(float DeltaTime)
{
	const FGeometry& Geometry = VideoArea->GetCachedGeometry();
	FVector2D Min;
	FVector2D Max;
	FVector2D Unused;
	USlateBlueprintLibrary::LocalToViewport(this, Geometry, FVector2D::ZeroVector, Min, Unused);
	USlateBlueprintLibrary::LocalToViewport(this, Geometry, FVector2D(Geometry.GetLocalSize()), Max, Unused);
	const FIntRect PixelRect(Min.IntPoint(), Max.IntPoint());

	//아직 그려지지 않았으면 플레이어 시점이 비치지 않게 계속 가림
	if (View->ShowOnMainView(*this, ChannelId, PixelRect))
	{
		LoadRemaining -= DeltaTime;
	}
	else
	{
		LoadRemaining = VideoLoadSeconds;
	}

	SetVideoVisible(LoadRemaining <= 0.f);
}

void UPipMonitorWidget::SetVideoVisible(bool bVisible)
{
	if (bVideoVisible != bVisible)
	{
		bVideoVisible = bVisible;
		OnVideoVisibleChanged.ExecuteIfBound(bVisible);
		Refresh();
	}
}

void UPipMonitorWidget::UpdateChat()
{
	const FChatFeed& Feed = Chat->Update(ChannelId);

	//방송을 껐다 켜거나 저장을 불러오면 번호가 처음부터 다시 시작됨
	if (LastChatSerial >= Feed.NextSerial)
	{
		ClearChat();
	}

	//줄을 넣은 프레임에는 높이가 아직 재어지지 않아 맨 아래에 못 미치므로, 넣을 때가 아니라 매 프레임 맞춤
	if (bFollowChat && ChatList->GetScrollOffset() < ChatList->GetScrollOffsetOfEnd())
	{
		ChatList->ScrollToEnd();
	}

	if (!ChatLineClass)
	{
		return;
	}

	bool bAdded = false;

	for (const FChatMessage& Message : Feed.Messages)
	{
		if (Message.Serial <= LastChatSerial)
		{
			continue;
		}

		if (UChatLineWidget* Line = CreateWidget<UChatLineWidget>(this, ChatLineClass))
		{
			Line->SetMessage(Message);
			ChatList->AddChild(Line);
		}

		LastChatSerial = Message.Serial;
		bAdded = true;
	}

	if (!bAdded)
	{
		return;
	}

	const int32 MaxLines = Feed.Messages.Num() + (bFollowChat ? 0 : ChatReadingExtraLines);

	while (ChatList->GetChildrenCount() > MaxLines)
	{
		ChatList->RemoveChildAt(0);
	}

	ChatEmptyText->SetVisibility(ESlateVisibility::Collapsed);
}

void UPipMonitorWidget::ClearChat()
{
	LastChatSerial = INDEX_NONE;
	bFollowChat = true;
	ChatList->ClearChildren();
	ChatList->ScrollToEnd();
	ChatEmptyText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPipMonitorWidget::Refresh()
{
	RefreshRemaining = RefreshInterval;
	RefreshTabs();
	const UChannelDefinition* Definition = FindDefinition();

	if (!Definition)
	{
		return;
	}

	const FChannelState* State = Progress->FindChannel(ChannelId);
	CreatePage->DiscardIfOpened();
	const bool bAnalytics = IsAnalyticsShown();
	WatchPage->SetVisibility(State && !bAnalytics ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	AnalyticsPage->SetVisibility(bAnalytics ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CreatePage->SetVisibility(State ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	ViewButtons->SetVisibility(State ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	//열려 있지 않은 채널에는 이름도 아이콘도 없으므로 방송 화면 대신 채널을 만드는 페이지를 보여 줌
	if (!State)
	{
		CreatePage->SetChannel(*Definition);
		CreatePage->RefreshAvailability();
		return;
	}

	WatchButton->SetButtonStyle(bAnalytics ? EStreamButtonStyle::Ghost : EStreamButtonStyle::Secondary);
	AnalyticsButton->SetButtonStyle(bAnalytics ? EStreamButtonStyle::Secondary : EStreamButtonStyle::Ghost);
	RefreshCover(*State);
	RefreshInfo(*State);
	StateBadge->SetVisibility(bVideoVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ClipHint->SetVisibility(bVideoVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	ChatEmptyText->SetText(State->BroadcastState != EBroadcastState::Offline ? LOCTEXT("ChatQuiet", "아직 채팅이 없습니다") : LOCTEXT("ChatOffline", "방송을 켜면 시청자들의 채팅이 올라옵니다"));

	if (bAnalytics)
	{
		AnalyticsPage->Refresh(*State, Clock->GetTotalMinutes());
	}
}

void UPipMonitorWidget::RefreshTabs()
{
	for (UChannelTabWidget* Tab : Tabs)
	{
		const FChannelState* State = Progress->FindChannel(Tab->GetChannelId());

		if (!State)
		{
			if (const AChannelStation* Station = Simulation->FindStation(Tab->GetChannelId()))
			{
				Tab->SetUnopened(Station->GetDefinition()->DisplayName);
			}

			continue;
		}

		switch (State->BroadcastState)
		{
		case EBroadcastState::Live:
			Tab->SetStatus(LOCTEXT("TabLive", "방송 중"), EStreamUIColor::BrandText);
			break;
		case EBroadcastState::Accident:
			Tab->SetStatus(LOCTEXT("TabAccident", "방송 사고"), EStreamUIColor::Warning);
			break;
		default:
			Tab->SetStatus(LOCTEXT("TabOffline", "꺼짐"), EStreamUIColor::TextDisabled);
			break;
		}
	}
}

void UPipMonitorWidget::RefreshCover(const FChannelState& State)
{
	const bool bOffline = State.BroadcastState == EBroadcastState::Offline;
	Cover->SetVisibility(bVideoVisible ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	CoverTitleText->SetText(bOffline ? LOCTEXT("OfflineTitle", "방송이 꺼져 있습니다") : LOCTEXT("LoadingTitle", "불러오는 중"));
	SetShownText(*CoverBodyText, bOffline ? LOCTEXT("OfflineBody", "아래에서 방송을 켜 주세요") : FText::GetEmpty());
}

void UPipMonitorWidget::RefreshInfo(const FChannelState& State)
{
	const bool bOffline = State.BroadcastState == EBroadcastState::Offline;
	StateBadge->SetState(State.BroadcastState);
	SubscribersText->SetText(FText::Format(LOCTEXT("Subscribers", "구독자 {0}명"), FormatCount(State.Subscribers)));
	BroadcastButton->SetLabel(bOffline ? LOCTEXT("TurnOn", "방송 켜기") : LOCTEXT("TurnOff", "방송 끄기"));
	//빨강은 폐쇄처럼 잃는 것이 있는 버튼에만 씀. 켜기는 눈에 띄게 흰색
	BroadcastButton->SetButtonStyle(bOffline ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	CloseButton->SetIsEnabled(Progress->CanCloseChannels());
	SetShownText(*CloseReasonText, Progress->CanCloseChannels() ? FText::GetEmpty() : LOCTEXT("CloseLocked", "튜토리얼을 마치면 폐쇄할 수 있습니다"));

	FText Stats = bOffline ? LOCTEXT("StatsOffline", "방송 꺼짐") : FText::Format(LOCTEXT("StatsViewers", "{0}명 시청 중"), FormatCount(State.Viewers));

	if (const TOptional<int64> Change = ChannelTrend::GetTodayChange(State))
	{
		FNumberFormattingOptions Options;
		Options.SetAlwaysSign(*Change != 0);
		Stats = FText::Format(LOCTEXT("StatsToday", "{0}   ·   오늘 구독자 {1}명"), Stats, FText::AsNumber(*Change, &Options));
	}

	StatsText->SetText(FText::Format(LOCTEXT("StatsClips", "{0}   ·   클립 {1}개"), Stats, CountClips(State)));
}

void UPipMonitorWidget::ShowClipMessage(const FText& Message)
{
	ClipMessageRemaining = Message.IsEmpty() ? 0.f : ClipMessageSeconds;
	ClipMessageText->SetText(Message);
	ClipMessage->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}

void UPipMonitorWidget::HandleVideoClicked()
{
	//가려 둔 영상은 아직 볼 수 없으므로 저장하지 않음
	if (bVideoVisible)
	{
		ShowClipMessage(UPipViewWidget::GetClipResultText(Simulation->SaveClip(ChannelId)));
	}
}

void UPipMonitorWidget::HandleChatScrolled(float ScrollOffset)
{
	bFollowChat = ScrollOffset >= ChatList->GetScrollOffsetOfEnd() - ChatFollowDistance;
}

void UPipMonitorWidget::HandleCreated()
{
	OnFocusReleased.ExecuteIfBound();
}

void UPipMonitorWidget::HandleProfileClicked()
{
	if (const UChannelDefinition* Definition = FindDefinition())
	{
		OnProfileRequested.ExecuteIfBound(*Definition);
	}
}

void UPipMonitorWidget::HandleBroadcast()
{
	const AChannelStation* Station = FindStation();

	if (!Station)
	{
		return;
	}

	if (!Station->IsBroadcasting())
	{
		SetBroadcasting(true);
		return;
	}

	ConfirmDialog->Open(LOCTEXT("TurnOffTitle", "방송을 끌까요?"), LOCTEXT("TurnOffBody", "보고 있던 시청자가 모두 나갑니다. 구독자는 그대로 남습니다."),
		LOCTEXT("TurnOffAction", "방송 끄기"), FSimpleDelegate::CreateUObject(this, &UPipMonitorWidget::SetBroadcasting, false));
}

void UPipMonitorWidget::SetBroadcasting(bool bOn)
{
	if (AChannelStation* Station = Simulation->FindStation(ChannelId))
	{
		Station->SetBroadcasting(bOn);
		Refresh();
	}
}

void UPipMonitorWidget::HandleClose()
{
	if (const UChannelDefinition* Definition = FindDefinition())
	{
		ConfirmDialog->Open(LOCTEXT("CloseTitle", "채널을 폐쇄할까요?"),
			FText::Format(LOCTEXT("CloseBody", "'{0}'의 구독자와 시청자를 모두 잃고 방송이 끝납니다.\n장비와 재고는 남아, 언제든 새로 개설할 수 있습니다."), Progress->GetChannelName(*Definition)),
			LOCTEXT("CloseAction", "폐쇄하기"), FSimpleDelegate::CreateUObject(this, &UPipMonitorWidget::CloseChannel));
	}
}

void UPipMonitorWidget::CloseChannel()
{
	//폐쇄 알림을 받아 화면을 다시 만듦
	Progress->CloseChannel(ChannelId);
}

void UPipMonitorWidget::HandleChannelChanged(FName ChangedId)
{
	HandleProgressLoaded();
}

void UPipMonitorWidget::HandleProfileChanged(FName ChangedId)
{
	if (bShown)
	{
		RefreshProfiles();
	}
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
		Progress->OnChannelProfileChanged.RemoveAll(this);
		Progress->OnProgressLoaded.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
