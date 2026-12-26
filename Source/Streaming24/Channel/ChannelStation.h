// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChannelStation.generated.h"

class AChannelMaterialItem;
class AStreamPlayerCharacter;
class UBroadcastCameraComponent;
class UBroadcastSimSubsystem;
class UChannelDefinition;
class UChannelMaterialDefinition;
class UStreamProgressSubsystem;
struct FChannelContext;
struct FChannelState;

//월드에 놓인 채널 공간 1곳. 채널 상태를 바꾸는 입구이며, 상태 값은 UStreamProgressSubsystem에만 보관
//채널별 외형과 정의는 BP에서 지정. 위치는 레벨 배치만으로 결정. 개설 전에는 숨겨지고 상호작용할 수 없음
UCLASS()
class STREAMING24_API AChannelStation : public AActor
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AChannelStation();

	const UChannelDefinition* GetDefinition() const { return Definition; }

	//방송 시뮬레이션에 등록되었고 채널이 개설된 상태인지 여부
	bool IsOpened() const;

	//개설 여부에 맞춰 표시와 콜리전 전환. 개설·로드 뒤 시뮬레이션이 호출
	void RefreshOpened();

	//저장을 불러온 뒤 시뮬레이션이 호출. 상태는 이미 불러온 값
	void NotifyProgressLoaded() { OnProgressLoaded(); }

	//저장된 재고와 어긋나지 않도록 꺼내 둔 재료를 모두 제거
	void DiscardTakenMaterials();

	//꺼내 둔 그 재료를 모두 보관함으로 되돌림. 재고에 포함되어 있으므로 물체만 제거
	void ReturnTakenMaterial(const UChannelMaterialDefinition& Material);

	//진행 중인 클립 이벤트에 맞춰 연출 액터 생성·제거. 이미 맞으면 아무것도 하지 않음
	void RefreshClipEvent();

	//같은 분에 같은 이벤트를 다시 시작해도 연출을 처음부터 보여 줌
	void RestartClipEvent();

	UBroadcastCameraComponent* GetBroadcastCamera() const { return BroadcastCamera; }

	//방송 사고 중에도 카메라는 켜져 있으므로 true
	UFUNCTION(BlueprintPure, Category = "Channel")
	bool IsBroadcasting() const;

	UFUNCTION(BlueprintCallable, Category = "Channel")
	void SetBroadcasting(bool bOn);

	//Amount는 게이지 전체에 대한 비율. 채널 규칙이 받아들이지 않으면 false 반환
	UFUNCTION(BlueprintCallable, Category = "Channel")
	bool Refill(int32 GaugeIndex, float Amount);

	//재고 중 보관함에 남아 있는 수량 (꺼내 놓은 재료와 채널에 놓인 재료 제외)
	int32 GetAvailableStock(const UChannelMaterialDefinition& Material) const;

	//꺼내 둔 것까지 더한 재고
	int32 GetTotalStock(const UChannelMaterialDefinition& Material) const;

	//써도 없어지지 않는 재료 중 지금 채널에 놓여 있는 것. 없으면 nullptr
	const UChannelMaterialDefinition* FindLoadedMaterial() const;

	//써도 없어지지 않는 재료가 보관함이 아니라 채널에 놓여 있는지 여부
	virtual bool IsMaterialPlaced(const UChannelMaterialDefinition& Material) const;

	//남은 재고가 없으면 nullptr. 재고는 실제로 쓸 때 줄어듦 (bReusable이면 줄지 않음)
	AChannelMaterialItem* TakeOutMaterial(const UChannelMaterialDefinition& Material, const FTransform& SpawnTransform);

	//채널 규칙이 지금 이 재료를 받아들이는지 여부
	bool CanUseMaterial(const UChannelMaterialDefinition& Material) const;

	//업그레이드를 반영한 보충 시간
	float GetRefillHoldTime(const UChannelMaterialDefinition& Material) const;

	//재료를 채널에 쓰고 물체를 제거. 받아들이지 않으면 그대로 두고 false 반환
	virtual bool UseMaterialItem(AChannelMaterialItem& Item);

	//빈손으로 보충 지점을 조준했을 때 할 수 있는 일의 문구. 비어 있으면 할 일이 없음
	virtual FText GetBareHandPrompt() const { return FText::GetEmpty(); }

	virtual float GetBareHandHoldTime() const { return 0.f; }

	virtual void InteractBareHand(AStreamPlayerCharacter& Interactor) {}
#pragma endregion

protected:
#pragma region "Protected Variables"
	//등록 뒤 바뀌면 안 되므로 배치된 인스턴스에서는 수정 불가
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel")
	TObjectPtr<UChannelDefinition> Definition;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel")
	TObjectPtr<UBroadcastCameraComponent> BroadcastCamera;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//재료를 채널에 쓴 직후 호출. 상태는 이미 바뀌어 있음. 채널별 연출용
	virtual void OnMaterialUsed(const UChannelMaterialDefinition& Material) {}

	//게임 안에서 저장을 불러온 직후 호출 (레벨은 다시 열리지 않음). 저장하지 않는 채널별 연출 값을 되돌리는 용도
	virtual void OnProgressLoaded() {}

	//개설되지 않았으면 nullptr. 포인터는 보관하지 않고 쓸 때마다 다시 얻음
	const FChannelState* GetChannelState() const { return FindState(); }

	//채널별 조작이 상태를 바꿀 때 사용. 개설되지 않았으면 nullptr
	FChannelState* FindState() const;

	//개설된 뒤에만 호출
	FChannelContext MakeContext() const;

	//상태를 바꾼 뒤 다음 스텝을 기다리지 않고 방송 상태에 반영
	void RefreshBroadcastState() const;

	//BeginPlay 전에는 nullptr
	UStreamProgressSubsystem* GetProgress() const { return Progress; }
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	//보관함에서 꺼내 아직 쓰지 않은 재료
	TArray<TWeakObjectPtr<AChannelMaterialItem>> TakenItems;

	//지금 화면에 나와 있는 이벤트. 같은 이벤트가 다시 시작된 경우는 끝나는 시각으로 구분
	FName ShownClipEventId;

	int32 ShownClipEndMinutes = 0;

	//연출이 끝나 스스로 사라진 액터는 다시 만들지 않음
	TWeakObjectPtr<AActor> ClipActor;

	bool bRegistered = false;
#pragma endregion

#pragma region "Private Functions"
	//상점의 꾸미기 중 이 공간에 놓을 자리가 없는 것을 로그로 알림
	void CheckDecorSlots() const;

	//재고가 있고 채널 규칙이 받아들이면 쓰고 true 반환
	bool UseMaterial(const UChannelMaterialDefinition& Material);

	void DestroyClipActor();
#pragma endregion
};
