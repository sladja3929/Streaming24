// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Interaction/StreamInteractable.h"
#include "MaterialRefillComponent.generated.h"

class AChannelMaterialItem;
class AChannelStation;

//재료를 들고 상호작용하면 채널에 보충하는 지점 (화로, 턴테이블 등). 빈손일 때 하는 일은 스테이션이 정함
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UMaterialRefillComponent : public UStaticMeshComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UMaterialRefillComponent();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionSubject_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;
#pragma endregion

private:
#pragma region "Private Functions"
	AChannelStation* GetStation() const;

	//플레이어가 이 채널의 재료를 들고 있으면 반환
	AChannelMaterialItem* GetUsableItem(const AStreamPlayerCharacter* Interactor) const;

	//빈손이고 스테이션에 빈손으로 할 일이 있는지 여부
	bool CanUseBareHand(const AStreamPlayerCharacter* Interactor) const;
#pragma endregion
};
