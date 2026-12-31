// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/Menu/StreamMenuScreen.h"
#include "PauseMenuWidget.generated.h"

class UMenuButtonWidget;

//일시정지 메뉴. 열려 있는 동안 게임 시간이 멈춤 (AStreamPlayerController::OpenPauseMenu)
UCLASS(Abstract)
class STREAMING24_API UPauseMenuWidget : public UStreamMenuScreen
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	//지금 날짜와 시각
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TimeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> SaveButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> TitleButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> QuitButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void HandleSave();
	void HandleTitle();
	void HandleQuit();

	void ReturnToTitle();
#pragma endregion
};
