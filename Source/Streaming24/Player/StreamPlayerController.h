// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "StreamPlayerController.generated.h"

class UPipHandheldWidget;
class UStreamScreenWidget;

//한 번에 하나의 화면을 열고, 열려 있는 동안 입력을 게임 대신 화면으로 보냄. 게임 시간은 멈추지 않음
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

	bool IsScreenOpen() const { return CurrentScreen != nullptr; }

	void ToggleHandheld(TSubclassOf<UPipHandheldWidget> HandheldClass);

	//꺼내지 않았으면 nullptr
	UPipHandheldWidget* GetHandheld() const { return bHandheldOut ? Handheld : nullptr; }
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual void BeginPlay() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UStreamScreenWidget> CurrentScreen;

	//보던 채널을 기억하도록 넣어도 없애지 않음
	UPROPERTY(Transient)
	TObjectPtr<UPipHandheldWidget> Handheld;

	bool bHandheldOut = false;
#pragma endregion

#pragma region "Private Functions"
	void RefreshHandheld();
#pragma endregion
};
