// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "ComputerScreenWidget.generated.h"

class UBorder;
class UChannelDefinition;
class UChannelNameDialogWidget;
class UMenuButtonWidget;
class UPipMonitorWidget;
class UShopScreenWidget;
class UWidgetSwitcher;
struct FChannelIcon;

//화면을 가득 채우는 PC 화면. 위쪽 탭으로 상점·일기예보·방송 화면을 오감. 페이지 내용은 PageSwitcher의 자식 순서대로 WBP에서 배치
//채널을 여는 일은 상점에서 골라도 방송 페이지의 채널 만들기에서 함
UCLASS(Abstract)
class STREAMING24_API UComputerScreenWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> PageSwitcher;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ShopTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ForecastTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> MonitorTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPipMonitorWidget> MonitorPage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UShopScreenWidget> ShopPage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UChannelNameDialogWidget> NameDialog;

	//게임 화면을 덮는 배경. 페이지마다 색이 다르고, 영상이 보이는 동안에는 뒤에 그려진 영상이 비치도록 걷음
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Dim;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;

	//이름 창이 열려 있거나 채널을 만들며 글을 쓰는 동안에는 글자 키로 화면이 닫히지 않음
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	//이름 창이나 방송 페이지의 확인 창이 열려 있으면 그것만 닫음
	virtual void RequestClose() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void ShowPage(int32 Index);

	//영상이 보이는 동안에는 본 화면 렌더러가 영상 밖을 검게 그리므로 배경이 없어도 화면이 그대로임
	void HandleVideoVisibleChanged(bool bVisible);

	//개설한 채널의 방송 이름과 아이콘을 바꾸는 창을 엶
	void AskProfileToEdit(const UChannelDefinition& Definition);

	//채널 이름은 바꾸지 않음
	FText SaveProfile(const FString& Name, const FString& Title, const FChannelIcon& Icon, FName ChannelId);

	//닫기 키가 계속 듣도록 포커스를 화면에 둠
	void TakeFocus();
#pragma endregion
};
