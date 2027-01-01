//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Interaction/StreamInteractable.h"
#include "RecordShelfComponent.generated.h"

class AChannelMaterialItem;
class ARecordStation;
class URecordDefinition;
class URecordSelectWidget;

//책장의 레코드 칸 전체를 덮는 조준 상자. 빈손이면 판을 고르는 화면을 열고, 재킷을 씌운 판을 들고 있으면 바로 꽂음
UCLASS(ClassGroup = (Streaming24))
class STREAMING24_API URecordShelfComponent : public UBoxComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	URecordShelfComponent();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;

	//선택 화면에서 고를 수 있는지 여부. 밖에 나온 판이 기계의 자리 수만큼 있으면 모두 불가
	bool CanSelect(const URecordDefinition& Record) const;

	//판을 재킷째 꺼내 손에 듦. 고를 수 없는 판이거나 빈손이 아니면 아무것도 하지 않음
	void TakeOutRecord(AStreamPlayerCharacter& Interactor, const URecordDefinition& Record) const;

	ARecordStation* GetStation() const;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TSubclassOf<URecordSelectWidget> ScreenClass;
#pragma endregion

private:
#pragma region "Private Functions"
	//이 채널에서 꺼내 손에 든 판. 없으면 nullptr
	AChannelMaterialItem* FindHeldItem(const AStreamPlayerCharacter* Interactor) const;
#pragma endregion
};
