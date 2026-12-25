//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "DecorSlotComponent.generated.h"

class UDecorShopItem;
class UPointLightComponent;
class UStreamProgressSubsystem;
struct FAccentLight;

//꾸미기 하나의 고정된 자리. PC에서 사서 놓은 상태면 물건을 보여 주고, 치웠거나 사지 않았으면 비어 있음
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UDecorSlotComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UDecorSlotComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetItemId(FName InItemId) { ItemId = InItemId; }

	FName GetItemId() const { return ItemId; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	//이 자리에 놓는 UDecorShopItem의 ItemId
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Decor")
	FName ItemId;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<const UDecorShopItem> Item;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	//불꽃·연기·유리
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PartMeshes;

	//불빛이 있는 물건을 처음 놓을 때 만듦
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> LightComponent;

	double FlickerTime = 0.0;

	bool bShown = false;
#pragma endregion

#pragma region "Private Functions"
	void SetShown(bool bInShown);

	void ApplyLight(const FAccentLight& Light);

	void SetGlow(float Level);
#pragma endregion
};
