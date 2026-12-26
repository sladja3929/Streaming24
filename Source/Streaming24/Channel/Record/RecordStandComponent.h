//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Interaction/StreamInteractable.h"
#include "RecordStandComponent.generated.h"

class ARecordItem;
class ARecordStation;

//재킷 받침대를 덮는 조준 상자. 판을 재킷째 들고 상호작용하면 재킷만 세우고 판은 손에 남음
UCLASS(ClassGroup = (Streaming24))
class STREAMING24_API URecordStandComponent : public UBoxComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	URecordStandComponent();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "s"))
	float HoldTime = 0.6f;
#pragma endregion

private:
#pragma region "Private Functions"
	ARecordStation* GetStation() const;

	//이 채널의 판을 재킷째 들고 있으면 반환
	ARecordItem* FindJacketItem(const AStreamPlayerCharacter* Interactor) const;
#pragma endregion
};
