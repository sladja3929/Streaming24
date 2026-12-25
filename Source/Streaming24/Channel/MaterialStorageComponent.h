//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Interaction/StreamInteractable.h"
#include "MaterialStorageComponent.generated.h"

class AChannelMaterialItem;
class AChannelStation;
class UChannelMaterialDefinition;

//채널 공간의 재료 보관함. 빈손이면 1개를 꺼내고, 같은 재료를 들고 있으면 다시 넣음
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UMaterialStorageComponent : public UStaticMeshComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UMaterialStorageComponent();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;

	//스테이션이 재료 목록으로 보관함을 직접 만들 때 사용
	void SetStoredMaterial(UChannelMaterialDefinition* InMaterial) { Material = InMaterial; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	//스테이션 채널 정의의 Materials에 있는 재료여야 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Material")
	TObjectPtr<UChannelMaterialDefinition> Material;

	UPROPERTY(EditDefaultsOnly, Category = "Material", meta = (ClampMin = "0", Units = "s"))
	float TakeOutHoldTime = 0.f;
#pragma endregion

private:
#pragma region "Private Functions"
	AChannelStation* GetStation() const;

	//플레이어가 이 보관함에서 꺼낸 재료를 들고 있으면 반환
	AChannelMaterialItem* GetReturnableItem(const AStreamPlayerCharacter* Interactor) const;
#pragma endregion
};
