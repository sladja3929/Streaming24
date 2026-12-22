// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

class AStreamPlayerCharacter;

//Target이 nullptr이면 프롬프트 숨김. HoldTime이 0보다 크면 꾹 누름형
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnInteractionFocusChanged, UObject*, Target, const FText&, Prompt, float, HoldTime);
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

	//상호작용 키 누름. 대상이 있어 입력을 소비했으면 true
	bool BeginInteract();

	//상호작용 키 뗌
	void EndInteract();

	UFUNCTION(BlueprintPure, Category = "Interaction")
	UObject* GetFocusedTarget() const { return FocusedTarget.Get(); }

	float GetTraceDistance() const { return TraceDistance; }

	const FText& GetFocusedPrompt() const { return FocusedPrompt; }

	//0보다 크면 꾹 누름형
	float GetFocusedHoldTime() const { return FocusedHoldTime; }

	//꾹 누름 진행률(0~1). 누르고 있지 않으면 0
	float GetHoldProgress() const;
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
	float FocusedHoldTime = 0.f;

	bool bHolding = false;
	float HoldElapsed = 0.f;
#pragma endregion

#pragma region "Private Functions"
	UObject* FindTarget() const;
	UObject* FindTargetNearAim(const FVector& Start, const FVector& End, const FCollisionQueryParams& Params) const;
	UObject* ResolveInteractable(AActor* Actor, UActorComponent* Component) const;
	void UpdateFocus();
	void UpdateHold(float DeltaTime);
	void CancelHold();
	void ExecuteInteract();
#pragma endregion
};
