// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "StreamInteractable.generated.h"

class AStreamPlayerCharacter;

UINTERFACE(MinimalAPI, BlueprintType)
class UStreamInteractable : public UInterface
{
	GENERATED_BODY()
};

//플레이어가 바라보고 상호작용할 수 있는 대상의 공통 인터페이스 (액터 또는 콜리전 컴포넌트가 구현)
class STREAMING24_API IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//지금 상호작용할 수 있는지 여부. false면 포커스 대상에서 제외
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool CanInteract(const AStreamPlayerCharacter* Interactor) const;

	//프롬프트에 표시할 행동 이름
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionPrompt(const AStreamPlayerCharacter* Interactor) const;

	//꾹 눌러야 하는 시간(초). 0이면 즉시형, 음수면 지금은 할 수 없어 프롬프트에 이유만 표시
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	float GetInteractionHoldTime(const AStreamPlayerCharacter* Interactor) const;

	//상호작용 실행. 꾹 누름형은 시간을 채운 뒤 호출
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(AStreamPlayerCharacter* Interactor);
#pragma endregion
};
