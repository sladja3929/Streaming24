// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CarryComponent.generated.h"

class AStreamCarryableItem;

//내려놓거나 든 물체가 제거되면 Item은 nullptr
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCarriedItemChanged, AStreamCarryableItem*, Item);

//물체를 한 번에 하나 들어 카메라 앞에 고정하고, 바라보는 표면에 내려놓음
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

	//놓을 자리가 없으면 계속 들고 있고 false 반환
	UFUNCTION(BlueprintCallable, Category = "Carry")
	bool PutDown();

	//지금 바라보는 방향에 놓을 자리가 있는지 여부 (충돌 검사를 하므로 표시용으로만 사용)
	bool CanPutDown() const;

	UFUNCTION(BlueprintPure, Category = "Carry")
	bool IsCarrying() const;

	UFUNCTION(BlueprintPure, Category = "Carry")
	AStreamCarryableItem* GetCarriedItem() const;
#pragma endregion

protected:
#pragma region "Protected Variables"
	//시점에서 내려놓을 위치까지 최대 거리
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0", Units = "cm"))
	float PutDownReach = 200.f;

	//내려놓을 위치에서 아래로 바닥을 찾는 최대 거리
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0", Units = "cm"))
	float PutDownDropHeight = 300.f;

	//이보다 가파른 면에는 놓지 않음
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0", ClampMax = "90", Units = "deg"))
	float MaxSurfaceAngle = 30.f;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY()
	TObjectPtr<USceneComponent> CarryAnchor;

	UPROPERTY()
	TObjectPtr<AStreamCarryableItem> CarriedItem;
#pragma endregion

#pragma region "Private Functions"
	//든 채로 소비되거나 제거된 물체의 참조 정리
	UFUNCTION()
	void HandleCarriedItemDestroyed(AActor* DestroyedActor);

	bool FindPutDownTransform(FVector& OutLocation, FRotator& OutRotation) const;

	//Start에서 물체를 수직으로 내려 안정적으로 놓이는 중심 위치 탐색
	bool FindRestCenter(const FVector& Start, const FQuat& Rotation, const FVector& Extent, const FCollisionQueryParams& Params, FVector& OutCenter) const;

	bool IsWalkableSurface(const FVector& Normal) const;
#pragma endregion
};
