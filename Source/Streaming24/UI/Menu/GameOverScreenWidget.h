// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menu/StreamMenuScreen.h"
#include "GameOverScreenWidget.generated.h"

class UMenuButtonWidget;
class UPanelWidget;

//대출을 갚지 못해 집을 잃었을 때의 화면. 최근 기상 저장으로 돌아가거나 새로 시작
UCLASS(Abstract)
class STREAMING24_API UGameOverScreenWidget : public UStreamMenuScreen
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	//기상 저장마다 하나씩 만드는 버튼
	UPROPERTY(EditDefaultsOnly, Category = "GameOver")
	TSubclassOf<UMenuButtonWidget> WakeButtonClass;

	//버틴 날과 누적 수익
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SummaryText;

	//기상 저장이 없으면 숨기는 목록 제목
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WakeTitle;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> WakeList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> NewGameButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> TitleButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;

	//돌아갈 때를 고르기 전에는 닫을 수 없음
	virtual void CloseMenu() override {}
#pragma endregion

private:
#pragma region "Private Functions"
	void BuildWakeList();

	void HandleWake(int32 SlotIndex);
	void HandleNewGame();
	void HandleTitle();
#pragma endregion
};
