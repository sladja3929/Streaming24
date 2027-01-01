// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "StreamMenuScreen.generated.h"

class UConfirmDialogWidget;
class USettingsPanelWidget;
class UTextBlock;

//타이틀과 일시정지 메뉴의 공통 부모. 같은 화면 안에서 설정 창과 확인 창을 겹쳐 엶
//닫기 키는 맨 위에 열린 것부터 하나씩 닫음
UCLASS(Abstract)
class STREAMING24_API UStreamMenuScreen : public UStreamScreenWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UStreamMenuScreen(const FObjectInitializer& ObjectInitializer);
#pragma endregion

protected:
#pragma region "Protected Variables"
	//메뉴 본문. 설정 창이 열려 있으면 숨김
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MainPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingsPanelWidget> SettingsPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UConfirmDialogWidget> ConfirmDialog;

	//저장 결과 등 한 줄 안내. 내용이 없으면 비워 둠
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void RequestClose() override;

	//설정 창과 확인 창이 모두 닫힌 상태에서 닫기 키를 눌렀을 때
	virtual void CloseMenu();

	void OpenSettings();

	void CloseSettings();

	void QuitGame();

	//튜토리얼부터 할지 건너뛸지 고르고 새 게임을 시작
	void AskNewGame();

	//화면을 닫고 게임으로 돌아감
	void EnterGame();
#pragma endregion

private:
#pragma region "Private Functions"
	void StartNewGame(bool bTutorial);
#pragma endregion
};
