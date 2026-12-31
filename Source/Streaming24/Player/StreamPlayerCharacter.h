// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "StreamPlayerCharacter.generated.h"

class AStreamCarryableItem;
class UCameraComponent;
class UCarryComponent;
class UDrowsinessWidget;
class UInputAction;
class UInputMappingContext;
class UInteractionComponent;
class UPipHandheldWidget;
class USleepScreenWidget;
class UStreamScreenWidget;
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
	virtual void Tick(float DeltaSeconds) override;

	//시선 기준점을 카메라 위치로 통일 (GetActorEyesViewPoint가 사용)
	virtual FVector GetPawnViewLocation() const override;

	UFUNCTION(BlueprintPure, Category = "Player")
	UInteractionComponent* GetInteractionComponent() const { return InteractionComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	UCarryComponent* GetCarryComponent() const { return CarryComponent; }

	//든 물체를 쓰는 상태면 끝내고 시점 고정을 풂
	void StopUsingItem();

	//든 물체를 쓰는 상태라 시점이 고정되어 있는지 여부
	bool IsUsingItem() const { return UsedItem.IsValid(); }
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

	//휠로 당겨 볼 수 있는 최대 배율
	UPROPERTY(EditDefaultsOnly, Category = "Player|Zoom", meta = (ClampMin = "1.0"))
	float MaxZoom = 3.f;

	//휠 한 칸마다 곱하거나 나누는 배율
	UPROPERTY(EditDefaultsOnly, Category = "Player|Zoom", meta = (ClampMin = "1.01"))
	float ZoomStep = 1.25f;

	//목표 배율을 따라가는 속도
	UPROPERTY(EditDefaultsOnly, Category = "Player|Zoom", meta = (ClampMin = "0.1"))
	float ZoomInterpSpeed = 12.f;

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

	//휠 입력. 휴대 화면을 꺼냈으면 채널 바꾸기(양수면 다음, 음수면 이전 채널), 아니면 줌(양수면 당기기)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PipChannelAction;

	//휴대 화면이 둘일 때 채널을 바꿀 화면 고르기
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PipSelectAction;

	//든 물체를 뒤집기 (레코드판의 앞면과 뒷면)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> TurnOverAction;

	//든 물체를 쓰는 상태를 켜고 끄기 (레코드판 닦기)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> UseItemAction;

	//든 물체를 쓰는 상태에서 누르고 있는 동안 실제로 쓰기 (솔로 문지르기)
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ApplyItemAction;

	//일시정지 메뉴 열기
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UPipHandheldWidget> PipHandheldClass;

	//잠든 동안과 수면 리포트를 보여 주는 화면
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<USleepScreenWidget> SleepScreenClass;

	//깨어 있는 시간 상한에 가까워지면 화면을 흐리는 위젯
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UDrowsinessWidget> DrowsinessClass;
#pragma endregion

#pragma region "Protected Functions"
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	float CurrentZoom = 1.f;
	float TargetZoom = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<UDrowsinessWidget> Drowsiness;

	//자는 동안에만 있음
	UPROPERTY(Transient)
	TObjectPtr<UStreamScreenWidget> SleepScreen;

	//지금 쓰고 있는 든 물체. 쓰는 도중 제거될 수 있음
	TWeakObjectPtr<AStreamCarryableItem> UsedItem;

	//쓰는 동안 왼쪽 버튼을 누르고 있는지 여부. 뒤집은 뒤에도 이어서 쓰는 데 사용
	bool bApplyHeld = false;
#pragma endregion

#pragma region "Private Functions"
	//설정의 시야각에 지금 확대 배율을 반영
	void UpdateFieldOfView();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void InteractPressed();
	void InteractReleased();
	void TogglePip();
	void SavePipClip();
	void HandleWheel(const FInputActionValue& Value);
	void SelectPipView();
	void TurnOverItem();
	void ToggleUseItem();
	void ApplyItemPressed();
	void ApplyItemReleased();
	void OpenPauseMenu();

	//쓸 수 없는 물체면 아무것도 하지 않음
	void StartUsingItem();

	//배율이 목표에 닿을 때까지만 틱을 켬
	void SetTargetZoom(float Zoom);

	//꺼내지 않았으면 nullptr
	UPipHandheldWidget* GetHandheld() const;

	void HandleSleepStarted();
	void HandleSleepReportReady();
	void HandleSleepEnded();

	//본 화면만 어둡게 하거나 되돌림. 위에 띄운 화면은 그대로 보임
	void FadeView(float FromAlpha, float ToAlpha, float Seconds) const;
#pragma endregion
};
