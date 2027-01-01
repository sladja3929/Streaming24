// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "LoanLetterWidget.generated.h"

class UMenuButtonWidget;
class UTextBlock;

//새 게임을 시작할 때 은행이 보낸 편지로 상황과 목표를 알리는 화면. 이야기 문장은 WBP에서 작성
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
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion
};
