// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/Theme/StreamUITheme.h"
#include "MenuButtonWidget.generated.h"

class UThemeButton;
class UThemeIcon;
class UThemeTextBlock;

//아이콘과 글이 있는 버튼. 메뉴 항목과 설정의 선택지에 함께 사용
UCLASS(Abstract)
class STREAMING24_API UMenuButtonWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FSimpleMulticastDelegate OnClicked;
#pragma endregion

#pragma region "Public Functions"
	void SetLabel(const FText& InLabel);

	void SetButtonStyle(EStreamButtonStyle InButtonStyle);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeButton> Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> Icon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> LabelText;

	UPROPERTY(EditAnywhere, Category = "Menu")
	FText Label;

	//비우면 아이콘 없이 글만 표시
	UPROPERTY(EditAnywhere, Category = "Menu")
	FName IconName;

	UPROPERTY(EditAnywhere, Category = "Menu")
	EStreamButtonStyle ButtonStyle = EStreamButtonStyle::Secondary;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void Refresh();

	UFUNCTION()
	void HandleClicked();
#pragma endregion
};
