// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menu/StreamMenuScreen.h"
#include "TitleScreenWidget.generated.h"

class UMenuButtonWidget;

//게임 레벨 위에 겹치는 타이틀 화면. 열려 있는 동안 시계만 멈추고 날씨와 숲은 계속 움직임 (AStreamPlayerController::OpenTitleScreen)
UCLASS(Abstract)
class STREAMING24_API UTitleScreenWidget : public UStreamMenuScreen
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ContinueButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> NewGameButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> QuitButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;

	//시작할 게임을 고르기 전에는 닫을 수 없음
	virtual void CloseMenu() override {}
#pragma endregion

private:
#pragma region "Private Functions"
	void HandleContinue();
	void HandleNewGame();

	void StartGame();
#pragma endregion
};
