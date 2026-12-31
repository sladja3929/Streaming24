// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/Theme/StreamUITheme.h"
#include "PipGaugeWidget.generated.h"

class UProgressBar;
class UTextBlock;

//방송 화면의 게이지 한 줄. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UPipGaugeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetGaugeName(const FText& DisplayName);

	//Ratio는 남은 비율(0~1)
	void SetRatio(float Ratio);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> RatioBar;

	UPROPERTY(EditDefaultsOnly, Category = "Gauge")
	EStreamUIColor NormalColor = EStreamUIColor::Text;

	UPROPERTY(EditDefaultsOnly, Category = "Gauge")
	EStreamUIColor LowColor = EStreamUIColor::Warning;

	//이 비율 아래면 LowColor로 표시
	UPROPERTY(EditDefaultsOnly, Category = "Gauge", meta = (ClampMin = "0", ClampMax = "1"))
	float LowRatio = 0.2f;
#pragma endregion
};
