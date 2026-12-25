// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Interaction/StreamCarryableItem.h"
#include "ChannelMaterialItem.generated.h"

class AChannelStation;
class UChannelMaterialDefinition;

//보관함에서 꺼낸 재료 1개. 재고에는 쓸 때까지 포함되어 있으며, 수량 관리는 스테이션이 담당
UCLASS()
class STREAMING24_API AChannelMaterialItem : public AStreamCarryableItem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	virtual void InitializeMaterial(AChannelStation& InStation, const UChannelMaterialDefinition& InMaterial);

	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;

	AChannelStation* GetStation() const { return Station.Get(); }

	const UChannelMaterialDefinition* GetMaterial() const { return Material; }
#pragma endregion

private:
#pragma region "Private Variables"
	TWeakObjectPtr<AChannelStation> Station;

	UPROPERTY(Transient)
	TObjectPtr<const UChannelMaterialDefinition> Material;
#pragma endregion
};
