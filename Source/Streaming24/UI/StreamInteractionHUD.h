// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "StreamInteractionHUD.generated.h"

//조준점과 상호작용 프롬프트만 그리는 임시 HUD. 3-5 HUD 위젯이 생기면 교체
UCLASS()
class STREAMING24_API AStreamInteractionHUD : public AHUD
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void DrawHUD() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void DrawPrompt(const FText& Text, float CenterX, float Y);
#pragma endregion
};
