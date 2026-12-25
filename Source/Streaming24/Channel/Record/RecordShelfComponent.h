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

//책장의 레코드 칸 전체를 덮는 조준 상자. 상호작용하면 판을 고르는 화면을 엶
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
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;

	//이 채널에서 꺼내 손에 든 판. 없으면 nullptr
	const URecordDefinition* FindHeldRecord(const AStreamPlayerCharacter* Interactor) const;

	//선택 화면에서 고를 수 있는지 여부. 턴테이블에 올린 판만 빼고 가진 판은 모두 가능
	bool CanSelect(const URecordDefinition& Record) const;

	//손에 든 판을 Record로 바꿈. 이미 들고 있던 판은 다시 꽂고, nullptr이면 꽂기만 함.
	//어딘가에 내려놓은 판이면 그 자리에서 거둬 옴
	void HoldRecord(AStreamPlayerCharacter* Interactor, const URecordDefinition* Record) const;

	ARecordStation* GetStation() const;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TSubclassOf<URecordSelectWidget> ScreenClass;
#pragma endregion

private:
#pragma region "Private Functions"
	AChannelMaterialItem* FindHeldItem(const AStreamPlayerCharacter* Interactor) const;
#pragma endregion
};
