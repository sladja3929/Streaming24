// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/StreamInteractable.h"
#include "StreamCarryableItem.generated.h"

class UStaticMeshComponent;

//플레이어가 집어 들고 내려놓을 수 있는 물체. 종류별 외형·프롬프트는 BP에서 지정
UCLASS()
class STREAMING24_API AStreamCarryableItem : public AActor, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AStreamCarryableItem();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;

	//액터 스케일을 적용한 메시 로컬 바운드 (루트가 메시라 액터 로컬과 동일)
	FBox GetScaledLocalBounds() const;

	FRotator GetHeldRotation() const { return HeldRotation; }

	float GetPutDownYaw() const { return PutDownYaw; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	FText PickUpPrompt = NSLOCTEXT("StreamCarryableItem", "PickUp", "들기");

	//0이면 누르는 즉시 집음
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0", Units = "s"))
	float PickUpHoldTime = 0.f;

	//손에 들었을 때 카메라 기준 회전. 중심 위치는 회전과 관계없이 유지
	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	FRotator HeldRotation = FRotator::ZeroRotator;

	//내려놓을 때 바라보는 방향에 더하는 수평 회전
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (Units = "deg"))
	float PutDownYaw = 0.f;
#pragma endregion
};
