// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "SettingsPanelWidget.generated.h"

class UMenuButtonWidget;
class USettingOptionWidget;
class USettingSliderWidget;

//타이틀과 일시정지 메뉴가 함께 쓰는 설정 창. 바꾸는 즉시 적용하고 닫을 때 저장
UCLASS(Abstract)
class STREAMING24_API USettingsPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FSimpleDelegate OnBack;
#pragma endregion

#pragma region "Public Functions"
	//지금 적용 중인 값을 읽어 표시
	void Refresh();

	void Save() const;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> BackButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> QualityOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> FrameLimitOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> WindowModeOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingSliderWidget> VolumeSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingSliderWidget> SensitivitySlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> MissionOption;

	//선택지로 보여 줄 프레임 제한. 0은 제한 없음
	UPROPERTY(EditDefaultsOnly, Category = "Setting")
	TArray<int32> FrameLimits = { 30, 60, 120, 0 };
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void HandleBack();
	void HandleQualityPicked(int32 Index);
	void HandleFrameLimitPicked(int32 Index);
	void HandleWindowModePicked(int32 Index);
	void HandleVolumeChanged(float Value);
	void HandleSensitivityChanged(float Value);
	void HandleMissionPicked(int32 Index);
#pragma endregion
};
