// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Streaming24GameModeBase.generated.h"

//기본 폰은 AStreamPlayerCharacter. 입력 에셋이 지정된 BP 폰은 BP_Streaming24GameMode에서 교체
UCLASS()
class STREAMING24_API AStreaming24GameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AStreaming24GameModeBase();
#pragma endregion
};
