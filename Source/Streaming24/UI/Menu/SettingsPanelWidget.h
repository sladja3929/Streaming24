// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "SettingsPanelWidget.generated.h"

class UMenuButtonWidget;
class USettingOptionWidget;
class USettingSliderWidget;
class UWidgetSwitcher;
enum class EStreamQualityGroup : uint8;

//타이틀과 일시정지 메뉴가 함께 쓰는 설정 창. 화면·그래픽·소리·게임 탭으로 나뉨. 바꾸는 즉시 적용하고 닫을 때 저장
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
	TObjectPtr<UMenuButtonWidget> DisplayTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> GraphicsTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> SoundTab;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButtonWidget> GameTab;

	//탭 버튼과 같은 순서의 네 페이지
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> TabPages;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> WindowModeOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> FrameLimitOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> ResolutionScaleOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> VSyncOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingSliderWidget> FieldOfViewSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> QualityOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> ShadowOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> FoliageOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> EffectsOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> TextureOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingSliderWidget> VolumeSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> BackgroundSoundOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingSliderWidget> SensitivitySlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> MissionOption;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USettingOptionWidget> BackgroundFrameLimitOption;

	//선택지로 보여 줄 프레임 제한. 0은 제한 없음
	UPROPERTY(EditDefaultsOnly, Category = "Setting")
	TArray<int32> FrameLimits = { 30, 60, 120, 0 };

	//다른 창을 쓰는 동안의 프레임 제한. 0은 제한 없음
	UPROPERTY(EditDefaultsOnly, Category = "Setting")
	TArray<int32> BackgroundFrameLimits = { 15, 30, 0 };
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//탭 순서대로
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMenuButtonWidget>> TabButtons;
#pragma endregion

#pragma region "Private Functions"
	void SetTab(int32 Index);

	//단계가 함께 바뀌는 항목들과 자동 배율의 값을 다시 표시
	void RefreshGraphics();

	void HandleBack();
	void HandleWindowModePicked(int32 Index);
	void HandleFrameLimitPicked(int32 Index);
	void HandleResolutionScalePicked(int32 Index);
	void HandleVSyncPicked(int32 Index);
	void HandleFieldOfViewChanged(float Value);
	void HandleQualityPicked(int32 Index);
	void HandleGroupPicked(int32 Index, EStreamQualityGroup Group);
	void HandleVolumeChanged(float Value);
	void HandleBackgroundSoundPicked(int32 Index);
	void HandleSensitivityChanged(float Value);
	void HandleMissionPicked(int32 Index);
	void HandleBackgroundFrameLimitPicked(int32 Index);
#pragma endregion
};
