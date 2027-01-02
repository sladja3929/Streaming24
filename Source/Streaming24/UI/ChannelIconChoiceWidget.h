// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ChannelIconChoiceWidget.generated.h"

class UThemeBorder;
class UThemeButton;
class UThemeChannelIcon;
struct FChannelIcon;

//채널 아이콘의 그림이나 배경색 하나를 고르는 동그란 버튼. 고른 것은 둘레에 테를 두름
UCLASS(Abstract)
class STREAMING24_API UChannelIconChoiceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FSimpleDelegate OnChosen;
#pragma endregion

#pragma region "Public Functions"
	void Show(const FChannelIcon& InIcon, bool bSelected);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeButton> Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> Ring;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeChannelIcon> Icon;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Functions"
	UFUNCTION()
	void HandleClicked();
#pragma endregion
};
