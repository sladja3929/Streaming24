// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "PipMonitorWidget.generated.h"

class UBroadcastViewSubsystem;
class UConfirmDialogWidget;
class UMenuButtonWidget;
class UPanelWidget;
class UPipViewWidget;
class UStreamProgressSubsystem;
class UUniformGridPanel;

//PC에서 개설한 채널을 모두 한 번에 보는 페이지. 보는 동안 가려진 본 화면은 그리지 않으므로 뒤를 불투명하게 덮어야 함
UCLASS(Abstract)
class STREAMING24_API UPipMonitorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//페이지를 펼치거나 접음. 접으면 캡처를 멈추고 본 화면을 다시 그림
	void SetShown(bool bInShown);

	//폐쇄할지 묻는 창을 닫음. 열려 있지 않았으면 false 반환
	bool CloseDialog();
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	TSubclassOf<UPipViewWidget> ViewClass;

	//화면들을 채워 넣을 영역의 크기
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	FVector2D GridSize = FVector2D(1600.0, 790.0);

	//한 칸에서 화면을 뺀 글자·게이지의 높이와 칸 사이 간격
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	FVector2D CellPadding = FVector2D(16.0, 96.0);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> ViewGrid;

	//채널마다 하나씩 만드는 폐쇄·다시 열기 버튼
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	TSubclassOf<UMenuButtonWidget> ChannelButtonClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChannelButtons;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UConfirmDialogWidget> ConfirmDialog;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UBroadcastViewSubsystem> View;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPipViewWidget>> Views;

	bool bShown = false;
#pragma endregion

#pragma region "Private Functions"
	void Rebuild();

	void RebuildChannelButtons();

	void AskClose(FName ChannelId);
	void CloseChannel(FName ChannelId);
	void ReopenChannel(FName ChannelId);

	//마우스를 올린 화면을 더 자주 찍음
	void HandleViewHovered(FName ChannelId);

	void HandleChannelChanged(FName ChannelId);
	void HandleProgressLoaded();
#pragma endregion
};
