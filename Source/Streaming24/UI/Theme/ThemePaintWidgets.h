// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Components/Widget.h"
#include "CoreMinimal.h"
#include "UI/Theme/StreamUITheme.h"
#include "ThemePaintWidgets.generated.h"

class SSkyDial;
class UStreamTuningData;
class UTexture2D;

USTRUCT(BlueprintType)
struct STREAMING24_API FSkyDialColors
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Sky")
	FLinearColor Top = FLinearColor::Black;

	//지평선 쪽
	UPROPERTY(EditAnywhere, Category = "Sky")
	FLinearColor Bottom = FLinearColor::Black;
};

//하루 중 어디쯤인지 보여 주는 작은 하늘. 해와 달이 뜨고 지는 시각에 맞춰 왼쪽 지평선에서 오른쪽 지평선으로 호를 그림
UCLASS(meta = (DisplayName = "Sky Dial"))
class STREAMING24_API USkyDial : public UWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme")
	FSkyDialColors MorningSky = { FLinearColor(FColor(0x5B, 0x7F, 0xB5)), FLinearColor(FColor(0xF7, 0xB5, 0x8A)) };

	UPROPERTY(EditAnywhere, Category = "Theme")
	FSkyDialColors DaySky = { FLinearColor(FColor(0x3A, 0x7F, 0xCF)), FLinearColor(FColor(0x9C, 0xCB, 0xF2)) };

	UPROPERTY(EditAnywhere, Category = "Theme")
	FSkyDialColors EveningSky = { FLinearColor(FColor(0x4A, 0x3F, 0x7A)), FLinearColor(FColor(0xF2, 0x8A, 0x55)) };

	UPROPERTY(EditAnywhere, Category = "Theme")
	FSkyDialColors NightSky = { FLinearColor(FColor(0x0B, 0x12, 0x30)), FLinearColor(FColor(0x2B, 0x38, 0x6B)) };

	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "0"))
	float CornerRadius = 10.f;

	//해와 달 아이콘의 크기
	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "1"))
	float BodySize = 20.f;
#pragma endregion

#pragma region "Public Functions"
	void SetTime(float MinuteOfDay, const UStreamTuningData& Tuning);

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual TSharedRef<SWidget> RebuildWidget() override;
#pragma endregion

private:
#pragma region "Private Variables"
	TSharedPtr<SSkyDial> Dial;

	//그리는 동안 해·달 텍스처가 해제되지 않게 잡아 둠
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BodyTexture;

	bool bSunUp = true;

	//떠 있는 해나 달이 뜬 순간 0, 지는 순간 1
	float Arc = 0.3f;

	FSkyDialColors Sky = DaySky;

	float StarOpacity = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void ApplyToSlate();
#pragma endregion
};
