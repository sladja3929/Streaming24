// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "DrowsinessWidget.generated.h"

class UBackgroundBlur;
class UBorder;
class USleepSubsystem;

//깨어 있는 시간 상한에 가까워질수록 게임 화면을 흐리고 어둡게 덮음. 졸리지 않으면 아무것도 그리지 않음
UCLASS(Abstract)
class STREAMING24_API UDrowsinessWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBackgroundBlur> Blur;

	//눈이 감기는 어둠
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Shade;

	UPROPERTY(EditDefaultsOnly, Category = "Drowsiness", meta = (ClampMin = "0", ClampMax = "100"))
	float MaxBlurStrength = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Drowsiness", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxShadeOpacity = 0.6f;

	//눈이 감겼다 뜨는 한 주기
	UPROPERTY(EditDefaultsOnly, Category = "Drowsiness", meta = (ClampMin = "0.1", Units = "s"))
	float BlinkSeconds = 5.f;

	//눈을 떴을 때 남는 정도. 조작할 수 있을 만큼 화면이 보여야 함
	UPROPERTY(EditDefaultsOnly, Category = "Drowsiness", meta = (ClampMin = "0", ClampMax = "1"))
	float OpenEyeRatio = 0.3f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<USleepSubsystem> Sleep;

	float BlinkTime = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void Refresh();
#pragma endregion
};
