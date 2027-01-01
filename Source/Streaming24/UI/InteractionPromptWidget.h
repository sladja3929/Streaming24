// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "InteractionPromptWidget.generated.h"

class AStreamPlayerCharacter;
class UInteractionComponent;
class UKeyHintBox;
class USizeBox;
class UTextBlock;
class UThemeBorder;
class UThemeProgressBar;

//화면 가운데의 조준점·상태·누르기 막대, 왼쪽 아래의 조작 목록, 가운데 아래의 든 물건 이름
UCLASS(Abstract)
class STREAMING24_API UInteractionPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//MissionKeys: 지금 임무에 필요해 강조할 조작의 키 (LMB, R 등)
	void Refresh(const AStreamPlayerCharacter& Player, TConstArrayView<FName> MissionKeys);
#pragma endregion

protected:
#pragma region "Protected Variables"
	//조준점과 그 아래 표시 전체. 든 물건을 쓰는 동안 숨김
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> FocusPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> CrosshairSize;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> Crosshair;

	//길게 누르는 동안에만 보임
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> HoldPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeProgressBar> HoldBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> StatusPanel;

	//지금 할 수 없는 이유, 없으면 대상의 수량이나 상태
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> HintPanel;

	//바라보는 대상에 할 행동과 든 물건의 조작
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UKeyHintBox> KeyHints;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> HeldNamePanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HeldNameText;

	UPROPERTY(EditDefaultsOnly, Category = "Crosshair", meta = (ClampMin = "1"))
	float IdleCrosshairSize = 6.f;

	//할 수 있는 일이 있을 때의 크기
	UPROPERTY(EditDefaultsOnly, Category = "Crosshair", meta = (ClampMin = "1"))
	float ActiveCrosshairSize = 14.f;

	//가운데 상태가 나타나는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Prompt", meta = (ClampMin = "0.01", Units = "s"))
	float StatusFadeTime = 0.12f;
#pragma endregion

private:
#pragma region "Private Variables"
	TWeakObjectPtr<UObject> ShownTarget;

	float StatusOpacity = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void RefreshHints(const AStreamPlayerCharacter& Player, bool bUsing, TConstArrayView<FName> MissionKeys);

	void RefreshHeldName(const AStreamPlayerCharacter& Player);

	void RefreshCrosshair(const UInteractionComponent& Interaction, bool bMission);

	void RefreshHold(const UInteractionComponent& Interaction);

	void RefreshStatus(const UInteractionComponent& Interaction);
#pragma endregion
};
