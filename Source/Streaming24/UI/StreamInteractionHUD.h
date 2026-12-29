// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "StreamInteractionHUD.generated.h"

//조준점, 상호작용 프롬프트, 짧은 알림만 그리는 임시 HUD. 3-5 HUD 위젯이 생기면 교체
UCLASS()
class STREAMING24_API AStreamInteractionHUD : public AHUD
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void DrawHUD() override;

	//화면 위쪽에 잠깐 알림 표시. 먼저 있던 알림은 바꿈
	void ShowMessage(const FText& Text);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Message", meta = (Units = "s"))
	float MessageDuration = 8.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	//지금은 할 수 없는 조작의 글자색
	static constexpr FLinearColor DisabledColor{0.32f, 0.32f, 0.32f};

	FText Message;

	double MessageEndTime = 0.0;
#pragma endregion

#pragma region "Private Functions"
	void HandleGoalReached();

	//DisabledText는 같은 줄 뒤에 회색으로 이어서 표시
	void DrawPrompt(const FText& Text, float CenterX, float Y, const FLinearColor& Color = FLinearColor::White, const FText& DisabledText = FText::GetEmpty());

	//Progress는 0~1
	void DrawProgressBar(float Progress, float CenterX, float Y);
#pragma endregion
};
