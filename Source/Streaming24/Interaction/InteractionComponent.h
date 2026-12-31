// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

class AStreamPlayerCharacter;

//Target이 nullptr이면 프롬프트 숨김. HoldTime이 0보다 크면 꾹 누름형. BlockReason이 있으면 막힌 상태
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FOnInteractionFocusChanged, UObject*, Target, const FText&, Prompt, const FText&, Status, float, HoldTime, const FText&, BlockReason);
//꾹 누름 진행률(0~1). 취소·완료 시 0
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractionHoldProgress, float, Progress);

//화면 중앙 라인트레이스로 상호작용 대상을 찾고, 즉시형·꾹 누름형 상호작용을 실행
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractionFocusChanged OnFocusChanged;

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractionHoldProgress OnHoldProgress;
#pragma endregion

#pragma region "Public Functions"
	UInteractionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	//상호작용 키 누름. 대상이 없거나 막혀 있으면 아무 일도 하지 않음
	void BeginInteract();

	//상호작용 키 뗌. 떼는 순간 실행하는 대상이면 시간을 채운 경우 실행
	void EndInteract();

	//누르고 있던 것을 실행하지 않고 취소
	void CancelHold();

	UFUNCTION(BlueprintPure, Category = "Interaction")
	UObject* GetFocusedTarget() const { return FocusedTarget.Get(); }

	const FText& GetFocusedPrompt() const { return FocusedPrompt; }

	//수량이나 상태. 없으면 비어 있음
	const FText& GetFocusedStatus() const { return FocusedStatus; }

	//지금 할 수 없는 이유. 할 수 있으면 비어 있음
	const FText& GetFocusedBlockReason() const { return FocusedBlockReason; }

	//대상이 있고 막혀 있지 않은지 여부
	bool CanInteractNow() const { return FocusedTarget.IsValid() && FocusedBlockReason.IsEmpty(); }

	//0보다 크면 꾹 누름형. 막혔을 때도 원래 시간
	float GetFocusedHoldTime() const { return FocusedHoldTime; }

	//꾹 누름 진행률(0~1). 누르고 있지 않으면 0
	float GetHoldProgress() const;

	//시간을 다 채워 키를 떼면 실행되는 상태인지 여부
	bool IsReadyToRelease() const { return bHolding && bExecuteOnRelease && HoldElapsed >= FocusedHoldTime; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float TraceDistance = 220.f;

	//조준선이 빗나가도 이 반경 안에 있으면 대상으로 인정
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float AimAssistRadius = 12.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY()
	TObjectPtr<AStreamPlayerCharacter> OwnerCharacter;

	TWeakObjectPtr<UObject> FocusedTarget;
	FText FocusedPrompt;
	FText FocusedStatus;
	FText FocusedBlockReason;
	float FocusedHoldTime = 0.f;

	//지금 할 행동이 다루는 물건
	FName FocusedSubject;

	bool bHolding = false;
	float HoldElapsed = 0.f;

	//지금 누르고 있는 대상을 키를 떼는 순간 실행할지 여부
	bool bExecuteOnRelease = false;
#pragma endregion

#pragma region "Private Functions"
	UObject* FindTarget() const;
	UObject* FindTargetNearAim(const FVector& Start, const FVector& End, const FCollisionQueryParams& Params) const;
	UObject* ResolveInteractable(AActor* Actor, UActorComponent* Component) const;
	void UpdateFocus();
	void UpdateHold(float DeltaTime);
	void ExecuteInteract();
#pragma endregion
};
