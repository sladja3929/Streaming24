//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Interaction/StreamInteractable.h"
#include "RecordStandComponent.generated.h"

class ARecordItem;
class ARecordStation;
class URecordDefinition;

//재킷 받침대를 덮는 조준 상자. 판을 재킷째 들고 상호작용하면 재킷만 세우고 판은 손에 남음
//판만 들고 그 판의 재킷에 상호작용하면 재킷을 다시 씌움
//자리가 여럿인 받침대에서는 재킷마다 하나씩이며, 빈손이면 그 재킷의 판을 기계에서 꺼냄
UCLASS(ClassGroup = (Streaming24))
class STREAMING24_API URecordStandComponent : public UBoxComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	URecordStandComponent();

	void SetSlot(int32 InSlot) { Slot = InSlot; }

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionSubject_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;
#pragma endregion

private:
#pragma region "Private Variables"
	//덮고 있는 받침대의 자리
	int32 Slot = 0;
#pragma endregion

#pragma region "Private Functions"
	ARecordStation* GetStation() const;

	//이 채널의 판을 재킷째 들고 있으면 반환
	ARecordItem* FindJacketItem(const AStreamPlayerCharacter* Interactor) const;

	//판만 들고 있고 그 재킷이 이 자리에 있으면 반환
	ARecordItem* FindBareItem(const AStreamPlayerCharacter* Interactor) const;

	//손에 든 이 채널의 판. 재킷은 따지지 않음
	ARecordItem* FindHeldItem(const AStreamPlayerCharacter* Interactor) const;

	//빈손으로 꺼낼 수 있는 이 자리의 판. 자리가 하나면 기계에서 바로 집으므로 nullptr
	const URecordDefinition* FindTakeOutDisc(const AStreamPlayerCharacter* Interactor) const;
#pragma endregion
};
