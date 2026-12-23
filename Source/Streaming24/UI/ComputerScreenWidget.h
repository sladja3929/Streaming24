// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "ComputerScreenWidget.generated.h"

class UButton;
class UWidgetSwitcher;

//PC 화면. 위쪽 탭으로 상점과 일기예보를 오감. 페이지 내용은 PageSwitcher의 자식 순서대로 WBP에서 배치
UCLASS(Abstract)
class STREAMING24_API UComputerScreenWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> PageSwitcher;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ShopTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ForecastTab;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void ShowPage(int32 Index);

	UFUNCTION()
	void HandleShopClicked();

	UFUNCTION()
	void HandleForecastClicked();
#pragma endregion
};
