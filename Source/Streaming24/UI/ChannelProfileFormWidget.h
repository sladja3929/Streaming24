// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Progress/ChannelState.h"
#include "ChannelProfileFormWidget.generated.h"

class UChannelDefinition;
class UChannelIconChoiceWidget;
class UEditableTextBox;
class UMenuButtonWidget;
class UPanelWidget;
class UThemeChannelIcon;
class UThemeTextBlock;

//채널 이름과 방송 이름을 짓고 아이콘의 그림과 배경색을 고르는 입력 양식. 비워 둔 칸에는 기본 이름이 회색으로 보이고, 그대로 확인하면 기본 이름과 기본 아이콘을 씀
//채널 만들기 페이지와 이름 창이 함께 씀. 확인했을 때 할 일은 파생 클래스가 정함
UCLASS(Abstract)
class STREAMING24_API UChannelProfileFormWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//글을 쓰는 중인지 여부. 쓰는 동안에는 글자 키가 화면을 닫지 않아야 함
	bool IsTyping() const;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> ChannelNameBox;

	//지금 글자 수와 최대 글자 수. 넘으면 경고색
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> ChannelNameCount;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> BroadcastTitleBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> BroadcastTitleCount;

	//지금 고른 아이콘의 모습
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeChannelIcon> IconPreview;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> PictureList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ColorList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ConfirmButton;

	UPROPERTY(EditDefaultsOnly, Category = "Channel Icon")
	TSubclassOf<UChannelIconChoiceWidget> ChoiceClass;

	//고르지 않은 값은 비워 두어 기본 아이콘을 쓰게 함
	FChannelIcon ChosenIcon;

	//마지막으로 글을 쓰던 칸
	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> LastBox;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;

	//State가 있으면 전에 지은 이름과 고른 아이콘을 채우고, 없으면 비움
	void Fill(const UChannelDefinition& Definition, const FChannelState* State);

	//버튼을 누르면 포커스가 화면으로 옮겨 가므로, 이어서 쓸 수 있게 쓰던 칸으로 되돌림
	void ReturnFocus();

	//글자 수 표시와 확인 버튼을 지금 쓴 글에 맞춤
	virtual void Refresh();

	//두 이름이 모두 최대 글자 수 안인지 여부
	virtual bool CanConfirm() const;

	//CanConfirm인 상태에서 확인 버튼을 눌렀을 때
	virtual void Confirm() {}

	//방송 이름 칸에서 Enter를 눌렀을 때
	virtual void HandleTitleEntered() {}

	void HandleConfirm();
#pragma endregion

private:
#pragma region "Private Variables"
	//UStreamUITheme의 그림과 배경색 순서대로 하나씩
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UChannelIconChoiceWidget>> PictureChoices;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UChannelIconChoiceWidget>> ColorChoices;

	//기본 아이콘을 정할 채널
	FName IconChannelId;
#pragma endregion

#pragma region "Private Functions"
	UChannelIconChoiceWidget* AddChoice(UPanelWidget& List);

	void ChoosePicture(FName Picture);

	void ChooseColor(FName Color);

	//미리보기와 고른 표시를 지금 고른 아이콘에 맞춤
	void RefreshIcon();

	UFUNCTION()
	void HandleTextChanged(const FText& Text);

	//Enter를 누르면 다음 칸으로 넘어감. 포커스를 잃을 때도 불려 쓰던 칸을 기억함
	UFUNCTION()
	void HandleNameCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UFUNCTION()
	void HandleTitleCommitted(const FText& Text, ETextCommit::Type CommitMethod);
#pragma endregion
};
