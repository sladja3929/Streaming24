// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "PipViewWidget.generated.h"

class UBroadcastBadgeWidget;
class UBroadcastSimSubsystem;
class UBroadcastViewSubsystem;
class UButton;
class UImage;
class UPanelWidget;
class UPipGaugeWidget;
class USizeBox;
class UStreamProgressSubsystem;
class UTextBlock;
enum class EClipResult : uint8;

DECLARE_DELEGATE_OneParam(FOnPipViewHovered, FName /*ChannelId*/);

//채널 하나의 방송 화면. 방송 카메라의 화면·상태·게이지를 보여 주고 클립을 저장. 휴대 화면과 PC 화면이 함께 사용
//이벤트가 나타난 것은 글이나 표시로 알리지 않음. 화면을 보고 알아채는 것이 놀이이므로 결과만 알림
UCLASS(Abstract)
class STREAMING24_API UPipViewWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//마우스를 쓸 수 있는 화면에서만 발생
	FOnPipViewHovered OnViewHovered;
#pragma endregion

#pragma region "Public Functions"
	//개설된 채널이 없으면 NAME_None
	void SetChannel(FName InChannelId);

	FName GetChannelId() const { return ChannelId; }

	//높이는 16:9로 맞춤
	void SetViewWidth(float Width);

	//지금 조작 중인 화면 표시
	void SetHighlighted(bool bHighlighted);

	EClipResult SaveClip();

	void ShowClipResult(EClipResult Result);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	TSubclassOf<UPipGaugeWidget> GaugeClass;

	//클립 결과 안내가 떠 있는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Pip", meta = (ClampMin = "0", Units = "s"))
	float MessageSeconds = 2.5f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> ViewSize;

	//방송 카메라 화면
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> BroadcastImage;

	//방송 화면 전체를 덮는 버튼
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ViewButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBroadcastBadgeWidget> StateBadge;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> GaugeList;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ViewersText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ClipCountText;

	//클립 결과 안내
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MessageText;

	//카메라가 꺼져 있을 때 화면 대신 보이는 위젯
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> OfflineOverlay;

	//조작 중인 화면에만 보이는 위젯
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HighlightMark;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	UPROPERTY(Transient)
	TObjectPtr<UBroadcastViewSubsystem> View;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	//게이지 정의 순서와 같음
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPipGaugeWidget>> Gauges;

	FName ChannelId;

	float MessageRemaining = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void Refresh();

	void ShowMessage(const FText& Message);

	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleHovered();
#pragma endregion
};
