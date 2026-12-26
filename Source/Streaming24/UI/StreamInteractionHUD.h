// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "StreamInteractionHUD.generated.h"

//조준점, 상호작용 프롬프트, 목표 달성 알림만 그리는 임시 HUD. 3-5 HUD 위젯이 생기면 교체
UCLASS()
class STREAMING24_API AStreamInteractionHUD : public AHUD
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void DrawHUD() override;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Goal", meta = (Units = "s"))
	float GoalMessageDuration = 8.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	double GoalMessageEndTime = 0.0;
#pragma endregion

#pragma region "Private Functions"
	void HandleGoalReached();
	void DrawPrompt(const FText& Text, float CenterX, float Y);

	//Progress는 0~1
	void DrawProgressBar(float Progress, float CenterX, float Y);
#pragma endregion
};
