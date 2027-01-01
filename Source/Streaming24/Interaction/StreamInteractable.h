// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "StreamInteractable.generated.h"

class AStreamPlayerCharacter;

//GetInteractionHoldTime이 돌려주는 공통 값. 도끼질처럼 누르는 것 자체가 놀이인 조작만 다른 시간을 씀
namespace StreamInteraction
{
	//한 번 누르면 바로 실행
	constexpr float Press = 0.f;

	//꾹 눌러야 실행. 방송 끄기, 판 꺼내기, 잠자기처럼 실수로 하면 안 되는 행동에만 씀
	constexpr float Confirm = 0.6f;
}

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
	//지금 상호작용할 수 있는지 여부. false면 포커스 대상에서 제외. 손에 든 물건과 관계없는 곳이면 false
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool CanInteract(const AStreamPlayerCharacter* Interactor) const;

	//왼쪽 아래 조작 목록에 표시할 행동. 누르는 키와 "길게 눌러"·"놓아서"는 HUD가 붙임
	//손에 든 물건의 이름과 수량·상태는 넣지 않음. 지금 할 수 없어도 여기서 할 행동을 돌려줌
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionPrompt(const AStreamPlayerCharacter* Interactor) const;

	//화면 가운데에 표시할 수량이나 상태 ("3/12개", "트는 중"). 알릴 것이 없으면 비움
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionStatus(const AStreamPlayerCharacter* Interactor) const;

	//지금 행동을 할 수 없는 이유. 비어 있으면 할 수 있음. 있으면 HUD가 행동을 회색으로 바꾸고 화면 가운데에 상태 대신 이유를 표시하며, 눌러도 실행되지 않음
	//할 일이 있으면 "~해 주세요", 상태면 "~습니다"로 적음
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FText GetInteractionBlockReason(const AStreamPlayerCharacter* Interactor) const;

	//꾹 눌러야 하는 시간(초). 특별한 이유가 없으면 StreamInteraction의 값 중 하나. 막혔을 때도 원래 시간을 돌려줌
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	float GetInteractionHoldTime(const AStreamPlayerCharacter* Interactor) const;

	//지금 할 행동이 다루는 물건의 이름. 같은 대상에서 물건만 바뀔 수 있으면 돌려줌. 누르는 동안 바뀌면 취소됨
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FName GetInteractionSubject(const AStreamPlayerCharacter* Interactor) const;

	//지금 할 행동의 이름 (StreamAction). 임무가 강조할 조작을 고를 때 사용. 임무에 쓰이지 않는 행동이면 비움
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	FName GetInteractionAction(const AStreamPlayerCharacter* Interactor) const;

	//꾹 누름형을 시간을 채운 뒤 키를 떼는 순간에 실행할지 여부. 다 채우기 전에 떼면 취소
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	bool ExecutesOnRelease(const AStreamPlayerCharacter* Interactor) const;

	//상호작용 실행. 꾹 누름형은 시간을 채운 뒤 호출
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(AStreamPlayerCharacter* Interactor);
#pragma endregion
};
