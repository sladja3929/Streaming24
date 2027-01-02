// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/ChannelProfileFormWidget.h"
#include "ChannelNameDialogWidget.generated.h"

class UTextBlock;

//화면 위에 띄우는 이름 창. 새 게임의 첫 채널을 만들 때와, 개설한 채널의 방송 이름과 아이콘을 바꿀 때 씀
UCLASS(Abstract)
class STREAMING24_API UChannelNameDialogWidget : public UChannelProfileFormWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//받은 쪽이 처리하지 못하면 그 이유를 돌려주고, 처리했으면 빈 글을 돌려줌
	DECLARE_DELEGATE_RetVal_ThreeParams(FText, FOnNamed, const FString& /*Name*/, const FString& /*Title*/, const FChannelIcon& /*Icon*/);

	//닫힌 뒤 발행. 글을 쓰던 칸이 가져간 포커스를 화면이 되찾을 때 씀
	FSimpleDelegate OnClosed;
#pragma endregion

#pragma region "Public Functions"
	//State가 있으면 전에 지은 이름과 고른 아이콘을 채워 넣음. 채널 이름은 개설할 때만 정하므로 그 밖에는 bCanName을 false로 주어 그 칸을 감춤
	void Open(const UChannelDefinition& Definition, const FChannelState* State, const FText& Title, const FText& Body, const FText& ConfirmLabel, bool bCanName, FOnNamed InOnNamed);

	void Close();

	bool IsOpen() const { return bOpen; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	//무엇을 하는 창인지. 확인했는데 처리하지 못했으면 그 이유로 바뀜
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> BodyText;

	//채널 이름을 쓰는 줄 전체
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ChannelNameField;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> CancelButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual bool CanConfirm() const override;
	virtual void Confirm() override;
	virtual void HandleTitleEntered() override;
#pragma endregion

private:
#pragma region "Private Variables"
	FOnNamed OnNamed;

	bool bOpen = false;
#pragma endregion
};
