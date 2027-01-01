// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ConfirmDialogWidget.generated.h"

class UMenuButtonWidget;
class UTextBlock;

//되돌릴 수 없는 행동 앞에서 한 번 더 묻는 창
UCLASS(Abstract)
class STREAMING24_API UConfirmDialogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void Open(const FText& Title, const FText& Body, const FText& ConfirmLabel, FSimpleDelegate InOnConfirmed);

	//할 일이 둘인 창. AltButton이 없는 위젯이면 첫 번째만 고를 수 있음
	void OpenChoice(const FText& Title, const FText& Body, const FText& ConfirmLabel, FSimpleDelegate InOnConfirmed, const FText& AltLabel, FSimpleDelegate InOnAltConfirmed);

	void Close();

	bool IsOpen() const { return bOpen; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BodyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ConfirmButton;

	//두 번째로 고를 수 있는 일. OpenChoice로 열었을 때만 보임
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UMenuButtonWidget> AltButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> CancelButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	FSimpleDelegate OnConfirmed;

	FSimpleDelegate OnAltConfirmed;

	bool bOpen = false;
#pragma endregion

#pragma region "Private Functions"
	void HandleConfirm();

	void HandleAlt();
#pragma endregion
};
