// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "SettingRowWidgets.generated.h"

class UMenuButtonWidget;
class UPanelWidget;
class UProgressBar;
class USlider;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FOnSettingOptionPicked, int32);
DECLARE_DELEGATE_OneParam(FOnSettingValueChanged, float);

//여러 선택지 중 하나를 고르는 설정 한 줄
UCLASS(Abstract)
class STREAMING24_API USettingOptionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FOnSettingOptionPicked OnPicked;
#pragma endregion

#pragma region "Public Functions"
	void SetOptions(const TArray<FText>& Labels);

	//범위를 벗어나면 아무것도 고르지 않은 상태로 표시
	void SetSelected(int32 Index);

	void SetOptionLabel(int32 Index, const FText& OptionLabel);

	void SetOptionEnabled(int32 Index, bool bEnabled);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> OptionBox;

	UPROPERTY(EditAnywhere, Category = "Setting")
	FText Label;

	UPROPERTY(EditDefaultsOnly, Category = "Setting")
	TSubclassOf<UMenuButtonWidget> OptionClass;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativePreConstruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMenuButtonWidget>> Options;
#pragma endregion

#pragma region "Private Functions"
	void HandleClicked(int32 Index);
#pragma endregion
};

//막대를 밀어 정하는 설정 한 줄
UCLASS(Abstract)
class STREAMING24_API USettingSliderWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FOnSettingValueChanged OnValueChanged;
#pragma endregion

#pragma region "Public Functions"
	void SetRange(float InMin, float InMax);

	//값에 Scale을 곱하고 반올림해 Format의 {0}에 넣어 표시. 정하지 않으면 백분율
	void SetDisplay(const FText& Format, float Scale);

	void SetValue(float Value);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> Slider;

	//슬라이더 뒤에 겹쳐 채워진 만큼을 표시
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> FillBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ValueText;

	UPROPERTY(EditAnywhere, Category = "Setting")
	FText Label;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	float MinValue = 0.f;

	float MaxValue = 1.f;

	//비어 있으면 백분율
	FText DisplayFormat;

	float DisplayScale = 100.f;
#pragma endregion

#pragma region "Private Functions"
	void Refresh(float Value);

	UFUNCTION()
	void HandleValueChanged(float Ratio);
#pragma endregion
};
