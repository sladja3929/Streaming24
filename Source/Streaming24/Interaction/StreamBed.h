// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/StreamInteractable.h"
#include "StreamBed.generated.h"

class UBoxComponent;

//수면을 시작하는 상호작용 지점. 침대 모델은 레벨에 따로 놓고 그 위를 덮는 영역만 가짐
UCLASS()
class STREAMING24_API AStreamBed : public AActor, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AStreamBed();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bed")
	TObjectPtr<UBoxComponent> InteractionBox;

	UPROPERTY(EditDefaultsOnly, Category = "Bed")
	FText SleepPrompt = NSLOCTEXT("StreamBed", "Sleep", "잠자기");

	//{0}은 깨어나는 시각
	UPROPERTY(EditDefaultsOnly, Category = "Bed")
	FText WakeStatus = NSLOCTEXT("StreamBed", "Wake", "{0} 기상");
#pragma endregion
};
