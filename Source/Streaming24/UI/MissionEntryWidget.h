// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "MissionEntryWidget.generated.h"

class UThemeBorder;
class UThemeIcon;
class UThemeTextBlock;
struct FMissionLine;

//임무 목록의 한 줄. 완료 표시, 할 일, 진행 수
UCLASS(Abstract)
class STREAMING24_API UMissionEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//bAnimate면 방금 완료된 줄의 표시를 잠깐 키움
	void SetLine(const FMissionLine& Line, bool bAnimate);

	void Advance(float DeltaTime);

	//남은 완료 연출을 건너뜀
	void FinishPop() { Advance(PopRemaining); }
#pragma endregion

protected:
#pragma region "Protected Variables"
	//완료 전에는 빈 동그라미, 완료하면 채운 동그라미
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> Mark;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> CheckIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> LabelText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> CountText;

	//완료 표시가 커졌다가 돌아오는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Mission", meta = (ClampMin = "0.01", Units = "s"))
	float PopTime = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Mission", meta = (ClampMin = "1"))
	float PopScale = 1.45f;
#pragma endregion

private:
#pragma region "Private Variables"
	bool bDone = false;

	float PopRemaining = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void ApplyPop();
#pragma endregion
};
