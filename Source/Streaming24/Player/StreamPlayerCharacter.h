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
class UPipScreenWidget;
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

	//방송 화면을 여닫는 입력. 없으면 방송 화면만 쓸 수 없음
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> TogglePipAction;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UPipScreenWidget> PipScreenClass;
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
	void OpenPip();
#pragma endregion
};
