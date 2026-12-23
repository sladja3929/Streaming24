// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "PipChannelEntryWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FOnPipChannelSelected, FName /*ChannelId*/);

//방송 화면의 채널 선택 버튼 하나. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UPipChannelEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FOnPipChannelSelected OnSelected;
#pragma endregion

#pragma region "Public Functions"
	void SetChannel(FName InChannelId, const FText& DisplayName);

	//보고 있는 채널은 누를 수 없는 모양으로 표시
	void SetSelected(bool bSelected);

	FName GetChannelId() const { return ChannelId; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SelectButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	FName ChannelId;
#pragma endregion

#pragma region "Private Functions"
	UFUNCTION()
	void HandleClicked();
#pragma endregion
};
