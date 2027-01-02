// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "PipMonitorWidget.generated.h"

class AChannelStation;
class UBroadcastBadgeWidget;
class UBroadcastSimSubsystem;
class UBroadcastViewSubsystem;
class UButton;
class UChannelDefinition;
class UChannelTabWidget;
class UChatLineWidget;
class UConfirmDialogWidget;
class UGameClockSubsystem;
class ULiveChatSubsystem;
class UMenuButtonWidget;
class UChannelAnalyticsWidget;
class UChannelCreatePageWidget;
class UPanelWidget;
class UScrollBox;
class UStreamProgressSubsystem;
class UTextBlock;
class UThemeChannelIcon;
class UThemeTextBlock;
struct FChannelState;

DECLARE_DELEGATE_OneParam(FOnVideoVisibleChanged, bool /*bVisible*/);
DECLARE_DELEGATE_OneParam(FOnChannelRequested, const UChannelDefinition& /*Definition*/);

//PC의 방송 페이지. 위쪽 탭에서 채널을 고르면 영상·시청자·구독자·채팅과 개설·방송 켜기·폐쇄를 한 화면에서 다룸
//영상은 위젯이 아니라 본 화면 렌더러가 VideoArea 자리에 그림. 영상이 보이는 동안 이 위젯의 뒤에 불투명한 것을 두지 않아야 함
//이벤트가 나타난 것은 글·표시·채팅으로 알리지 않음. 화면을 보고 알아채는 것이 놀이이므로 결과만 알림
UCLASS(Abstract)
class STREAMING24_API UPipMonitorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FOnVideoVisibleChanged OnVideoVisibleChanged;

	//채널을 만들어 글을 쓰던 칸이 사라진 뒤 발행. 화면이 포커스를 되찾을 때 씀
	FSimpleDelegate OnFocusReleased;

	//이름과 아이콘을 바꾸는 버튼을 눌렀을 때 발행
	FOnChannelRequested OnProfileRequested;
#pragma endregion

#pragma region "Public Functions"
	//페이지를 펼치거나 접음. 접으면 본 화면이 플레이어 시점으로 돌아감
	void SetShown(bool bInShown);

	//채널 만들기 페이지에서 글을 쓰는 중인지 여부
	bool IsTyping() const;

	//확인하는 창을 닫음. 열려 있지 않았으면 false 반환
	bool CloseDialog();
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Channel")
	TSubclassOf<UChannelTabWidget> TabClass;

	UPROPERTY(EditDefaultsOnly, Category = "Channel")
	TSubclassOf<UChatLineWidget> ChatLineClass;

	//채널을 바꾸거나 방송을 켠 직후 영상을 가려 두는 시간. 노출과 안티앨리어싱이 자리 잡는 모습을 감춤
	UPROPERTY(EditDefaultsOnly, Category = "Video", meta = (ClampMin = "0", Units = "s"))
	float VideoLoadSeconds = 0.4f;

	//클립 결과 안내가 떠 있는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Video", meta = (ClampMin = "0", Units = "s"))
	float ClipMessageSeconds = 2.5f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChannelTabs;

	//방송 보기와 채널 분석을 바꾸는 버튼 묶음. 개설한 채널에서만 보임
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ViewButtons;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> WatchButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> AnalyticsButton;

	//영상·관리·채팅 전체
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WatchPage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UChannelAnalyticsWidget> AnalyticsPage;

	//열려 있지 않은 채널을 골랐을 때 영상과 채팅 대신 나오는 페이지
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UChannelCreatePageWidget> CreatePage;

	//영상이 나올 자리. 16:9로 두고 안에 불투명한 바탕을 넣지 않음
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> VideoArea;

	//누르면 클립을 저장하는, 영상과 같은 크기의 투명한 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> VideoButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBroadcastBadgeWidget> StateBadge;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ClipMessage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ClipMessageText;

	//영상이 없을 때 그 자리를 덮는 안내
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Cover;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CoverTitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CoverBodyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	//영상을 누르면 클립이 저장된다는 안내. 영상이 나올 때만 보임
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ClipHint;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeChannelIcon> ChannelIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ChannelNameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SubscribersText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> BroadcastButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> CloseButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ProfileButton;

	//폐쇄할 수 없는 이유
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CloseReasonText;

	//시청 현황. 채널을 키우는 안내는 채널 분석에만 보임
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> ChatList;

	//채팅이 없을 때의 안내
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ChatEmptyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UConfirmDialogWidget> ConfirmDialog;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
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
	TObjectPtr<ULiveChatSubsystem> Chat;

	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UChannelTabWidget>> Tabs;

	//보고 있는 채널. 레벨에 스테이션이 하나도 없으면 None
	FName ChannelId;

	bool bShown = false;

	bool bVideoVisible = false;

	//분석 화면을 골랐는지 여부. 채널을 바꿔도 이어짐
	bool bWantsAnalytics = false;

	//영상을 더 가려 둘 시간
	float LoadRemaining = 0.f;

	float ClipMessageRemaining = 0.f;

	//글과 버튼을 다음에 갱신할 때까지 남은 시간
	float RefreshRemaining = 0.f;

	//채팅창에 넣은 마지막 채팅의 번호. 아직 없으면 INDEX_NONE
	int32 LastChatSerial = INDEX_NONE;

	//새 채팅을 따라 내려가는 중인지 여부. 위로 올려 읽는 동안에는 멈춤
	bool bFollowChat = true;
#pragma endregion

#pragma region "Private Functions"
	//레벨의 스테이션으로 탭을 다시 만들고 보던 채널을 이어서 보여 줌
	void Rebuild();

	void SelectChannel(FName InChannelId);

	const AChannelStation* FindStation() const;
	const UChannelDefinition* FindDefinition() const;

	//개설하지 않은 채널은 분석할 것이 없어 늘 방송 화면
	bool IsAnalyticsShown() const;

	void SetAnalytics(bool bAnalytics);

	//영상 자리에 방송 카메라를 맞추고, 그려지기 전까지 가려 둠
	void UpdateVideo(float DeltaTime);

	void SetVideoVisible(bool bVisible);

	void UpdateChat();

	void ClearChat();

	//글과 버튼을 지금 상태에 맞춤
	void Refresh();

	void RefreshTabs();

	//탭과 영상 아래의 이름과 아이콘을 플레이어가 정한 것에 맞춤
	void RefreshProfiles();

	void RefreshCover(const FChannelState& State);
	void RefreshInfo(const FChannelState& State);

	void ShowClipMessage(const FText& Message);

	void HandleCreated();
	void HandleBroadcast();
	void HandleClose();
	void HandleProfileClicked();

	void SetBroadcasting(bool bOn);
	void CloseChannel();

	void HandleChannelChanged(FName ChangedId);
	void HandleProfileChanged(FName ChangedId);
	void HandleProgressLoaded();

	UFUNCTION()
	void HandleVideoClicked();

	UFUNCTION()
	void HandleChatScrolled(float ScrollOffset);
#pragma endregion
};
