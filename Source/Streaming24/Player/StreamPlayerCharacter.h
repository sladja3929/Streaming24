// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "StreamPlayerCharacter.generated.h"

class UCameraComponent;
class UCarryComponent;
class UInputAction;
class UInputMappingContext;
class UInteractionComponent;
class UPipHandheldWidget;
struct FInputActionValue;

//1인칭 플레이어. 입력을 이동·시점·상호작용·들기 컴포넌트로 전달
UCLASS()
class STREAMING24_API AStreamPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AStreamPlayerCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

	//시선 기준점을 카메라 위치로 통일 (GetActorEyesViewPoint가 사용)
	virtual FVector GetPawnViewLocation() const override;

	UFUNCTION(BlueprintPure, Category = "Player")
	UInteractionComponent* GetInteractionComponent() const { return InteractionComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	UCarryComponent* GetCarryComponent() const { return CarryComponent; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UCameraComponent> Camera;

	//든 물체의 중심이 놓이는 카메라 앞 위치
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<USceneComponent> CarryAnchor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UInteractionComponent> InteractionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
	TObjectPtr<UCarryComponent> CarryComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	//휴대 방송 화면을 꺼내고 넣는 입력. 아래 입력까지 하나라도 없으면 그 조작만 쓸 수 없음
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> TogglePipAction;

	//휴대 화면에 보이는 장면을 클립
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PipClipAction;

	//휴대 화면의 채널 바꾸기. 양수면 다음, 음수면 이전 채널
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PipChannelAction;

	//휴대 화면이 둘일 때 채널을 바꿀 화면 고르기
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PipSelectAction;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UPipHandheldWidget> PipHandheldClass;
#pragma endregion

#pragma region "Protected Functions"
	virtual void PostInitializeComponents() override;
#pragma endregion

private:
#pragma region "Private Functions"
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void InteractPressed();
	void InteractReleased();
	void TogglePip();
	void SavePipClip();
	void StepPipChannel(const FInputActionValue& Value);
	void SelectPipView();

	//꺼내지 않았으면 nullptr
	UPipHandheldWidget* GetHandheld() const;
#pragma endregion
};
