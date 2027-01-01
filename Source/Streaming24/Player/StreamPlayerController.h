// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "StreamPlayerController.generated.h"

class UPipHandheldWidget;
class UStreamScreenWidget;

//한 번에 하나의 화면을 열고, 열려 있는 동안 입력을 게임 대신 화면으로 보냄. 일시정지 메뉴 외에는 게임 시간이 멈추지 않음
//휴대 방송 화면은 입력을 가져가지 않아 따로 다루고, 다른 화면이 열린 동안에는 숨김
UCLASS()
class STREAMING24_API AStreamPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//이미 열린 화면이 있으면 nullptr 반환
	UStreamScreenWidget* OpenScreen(TSubclassOf<UStreamScreenWidget> ScreenClass);

	void CloseScreen();

	//다른 화면이 열려 있으면 열지 않음
	void OpenPauseMenu();

	//게임 오버면 열려 있는 화면을 닫고 게임 오버 화면을 엶. 자는 동안에는 수면 리포트를 닫은 뒤에 다시 부름
	void ShowGameOver();

	bool IsScreenOpen() const { return CurrentScreen != nullptr; }

	void ToggleHandheld(TSubclassOf<UPipHandheldWidget> HandheldClass);

	//꺼내지 않았으면 nullptr
	UPipHandheldWidget* GetHandheld() const { return bHandheldOut ? Handheld : nullptr; }
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UStreamScreenWidget> CurrentScreen;

	//보던 채널을 기억하도록 넣어도 없애지 않음
	UPROPERTY(Transient)
	TObjectPtr<UPipHandheldWidget> Handheld;

	bool bHandheldOut = false;

	//지금 화면이 게임을 일시정지했는지 여부
	bool bScreenPausedGame = false;

	bool bTitleOpen = false;
#pragma endregion

#pragma region "Private Functions"
	//게임을 일시정지하는 화면을 엶
	bool OpenPausedScreen(const TSoftClassPtr<UStreamScreenWidget>& ScreenClass);

	//새 게임의 상황과 목표를 알리는 편지. 열려 있는 화면은 닫음
	void ShowLoanLetter();

	void RefreshHandheld();

	//시계를 멈추고, 레벨에 TitleCamera 태그가 있는 카메라가 있으면 그 시점으로 보여 줌
	void OpenTitleScreen();

	void FinishTitleScreen();
#pragma endregion
};
