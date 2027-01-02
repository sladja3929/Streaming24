// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "LoanLetterWidget.generated.h"

class UChannelDefinition;
class UChannelNameDialogWidget;
class UMenuButtonWidget;
class UTextBlock;
struct FChannelIcon;

//새 게임을 시작할 때 은행이 보낸 편지로 상황과 목표를 알리는 화면. 이야기 문장은 WBP에서 작성
//튜토리얼부터 시작하면 편지를 닫을 때 처음부터 운영하는 채널을 개설하는 창이 이어짐. 건너뛰면 기본 이름으로 시작
UCLASS(Abstract)
class STREAMING24_API ULoanLetterWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	//첫 상환일, 주기, 총액. 튜닝 값에서 만들어 규칙과 어긋나지 않게 함
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TermsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UChannelNameDialogWidget> NameDialog;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	//개설할 채널이 남아 있으면 닫지 않고 개설 창을 엶. 개설 창이 열려 있으면 그것만 닫고 편지로 돌아감
	virtual void RequestClose() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//개설 창에서 확인을 눌렀는지 여부
	bool bChannelOpened = false;
#pragma endregion

#pragma region "Private Functions"
	//편지를 닫기 전에 개설할 채널. 처음부터 운영하는 채널은 하나뿐이라고 봄. 없으면 nullptr
	const UChannelDefinition* FindFirstChannel() const;

	FText OpenFirstChannel(const FString& Name, const FString& Title, const FChannelIcon& Icon, FName ChannelId);

	void HandleDialogClosed();
#pragma endregion
};
