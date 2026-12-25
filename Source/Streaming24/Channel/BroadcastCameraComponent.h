// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Interaction/StreamInteractable.h"
#include "BroadcastCameraComponent.generated.h"

class AChannelStation;

//채널 공간의 방송 카메라. 소유한 스테이션의 방송을 현장에서 켜고 끄는 상호작용 지점
UCLASS(ClassGroup = (Streaming24))
class STREAMING24_API UBroadcastCameraComponent : public UStaticMeshComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UBroadcastCameraComponent();

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;

	float GetFieldOfView() const { return FieldOfView; }

	bool NeedsShadows() const { return bNeedsShadows; }

	void SetNeedsShadows(bool bInNeedsShadows) { bNeedsShadows = bInNeedsShadows; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Broadcast")
	FText TurnOnPrompt = NSLOCTEXT("BroadcastCamera", "TurnOn", "방송 켜기");

	UPROPERTY(EditDefaultsOnly, Category = "Broadcast")
	FText TurnOffPrompt = NSLOCTEXT("BroadcastCamera", "TurnOff", "방송 끄기");

	UPROPERTY(EditDefaultsOnly, Category = "Broadcast", meta = (ClampMin = "0", Units = "s"))
	float TurnOnHoldTime = 0.f;

	//끄면 시청자가 0이 되므로 실수로 누르지 않게 꾹 누름
	UPROPERTY(EditDefaultsOnly, Category = "Broadcast", meta = (ClampMin = "0", Units = "s"))
	float TurnOffHoldTime = 0.5f;

	//방송 화면의 가로 시야각
	UPROPERTY(EditDefaultsOnly, Category = "Broadcast", meta = (ClampMin = "5", ClampMax = "170", Units = "deg"))
	float FieldOfView = 90.f;

	//그림자를 끄면 햇빛이 벽을 뚫고 들어오는 실내 카메라에서 켬. 그림자를 필요한 카메라에만 그리는 그래픽 단계에서 사용
	UPROPERTY(EditDefaultsOnly, Category = "Broadcast")
	bool bNeedsShadows = false;
#pragma endregion

private:
#pragma region "Private Functions"
	AChannelStation* GetStation() const;
#pragma endregion
};
