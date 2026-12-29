// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CarryComponent.generated.h"

class AStreamCarryableItem;

//든 물체를 쓰거나 되돌려 제거되면 Item은 nullptr
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCarriedItemChanged, AStreamCarryableItem*, Item);

//물체를 한 번에 하나 들어 카메라 앞에 고정. 되돌리거나 쓰는 것은 꺼낸 곳과 목적지의 상호작용이 물체를 손에서 놓게 해서 처리
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UCarryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(BlueprintAssignable, Category = "Carry")
	FOnCarriedItemChanged OnCarriedItemChanged;
#pragma endregion

#pragma region "Public Functions"
	UCarryComponent();

	//든 물체를 붙일 기준 컴포넌트 지정
	void SetCarryAnchor(USceneComponent* InAnchor);

	UFUNCTION(BlueprintCallable, Category = "Carry")
	bool PickUp(AStreamCarryableItem* Item);

	UFUNCTION(BlueprintPure, Category = "Carry")
	bool IsCarrying() const;

	UFUNCTION(BlueprintPure, Category = "Carry")
	AStreamCarryableItem* GetCarriedItem() const;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY()
	TObjectPtr<USceneComponent> CarryAnchor;

	UPROPERTY()
	TObjectPtr<AStreamCarryableItem> CarriedItem;
#pragma endregion

#pragma region "Private Functions"
	//놓을 자리로 가기 시작한 물체는 더 이상 든 물체가 아님
	void HandleItemLeftHand();

	//든 채로 제거된 물체의 참조 정리
	UFUNCTION()
	void HandleCarriedItemDestroyed(AActor* DestroyedActor);
#pragma endregion
};
