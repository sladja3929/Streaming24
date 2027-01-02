// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Progress/ChannelState.h"
#include "ChannelStation.generated.h"

class AChannelMaterialItem;
class AStreamPlayerCharacter;
class UBroadcastCameraComponent;
class UBroadcastSimSubsystem;
class UChannelDefinition;
class UChannelMaterialDefinition;
class UMaterialBillboardComponent;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UStreamProgressSubsystem;
struct FChannelContext;

//월드에 놓인 채널 공간 1곳. 채널 상태를 바꾸는 입구이며, 상태 값은 UStreamProgressSubsystem에만 보관
//채널별 외형과 정의는 BP에서 지정. 위치는 레벨 배치만으로 결정
//장비와 채널은 따로임. 시작 장비를 사면 나타나 바로 조작할 수 있고, 채널을 개설한 동안에만 방송할 수 있음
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

	//장비를 가져 조작할 수 있는지 여부. 채널을 열지 않아도 true
	bool CanOperate() const { return FindState() != nullptr; }

	//장비를 가졌는지에 맞춰 표시와 콜리전 전환. 구매·로드 뒤 시뮬레이션이 호출
	void RefreshShown();

	//장비를 들이거나 저장을 불러온 뒤 시뮬레이션이 호출. 상태는 이미 준비된 값
	void NotifyProgressLoaded() { OnProgressLoaded(); }

	//저장된 재고와 어긋나지 않도록 꺼내 든 재료를 모두 제거
	void DiscardTakenMaterials();

	//진행 중인 클립 이벤트에 맞춰 연출 액터 생성·제거. 이미 맞으면 아무것도 하지 않음
	void RefreshClipEvent();

	//같은 분에 같은 이벤트를 다시 시작해도 연출을 처음부터 보여 줌
	void RestartClipEvent();

	UBroadcastCameraComponent* GetBroadcastCamera() const { return BroadcastCamera; }

	//카메라와 함께 움직이는 표시등·빛 번짐·받침. 메시를 비운 채널에서도 부품은 있음
	TArray<UPrimitiveComponent*, TInlineAllocator<5>> GetCameraParts() const;

	//방송 사고 중에도 카메라는 켜져 있으므로 true
	UFUNCTION(BlueprintPure, Category = "Channel")
	bool IsBroadcasting() const;

	UFUNCTION(BlueprintCallable, Category = "Channel")
	void SetBroadcasting(bool bOn);

	//Amount는 게이지 전체에 대한 비율. 채널 규칙이 받아들이지 않으면 false 반환
	UFUNCTION(BlueprintCallable, Category = "Channel")
	bool Refill(int32 GaugeIndex, float Amount);

	//재고 중 보관함에 남아 있는 수량 (꺼내 든 재료와 채널에 놓인 재료 제외)
	int32 GetAvailableStock(const UChannelMaterialDefinition& Material) const;

	//보관함에 보이는 수량. 기본은 남아 있는 수량이고, 옮기는 연출이 있는 채널은 도착한 만큼만 셈
	virtual int32 GetDisplayedStock(const UChannelMaterialDefinition& Material) const;

	//꺼내 든 것까지 더한 재고
	int32 GetTotalStock(const UChannelMaterialDefinition& Material) const;

	//보관함에서 꺼내 아직 쓰거나 되돌리지 않은 물체 수
	int32 GetTakenCount() const;

	//써도 없어지지 않는 재료 중 지금 채널에 놓여 있는 것. 없으면 nullptr
	const UChannelMaterialDefinition* FindLoadedMaterial() const;

	//재료 1개가 보관함이 아니라 채널에 놓여 있는지 여부. 기본은 써도 없어지지 않는 재료만 해당
	virtual bool IsMaterialPlaced(const UChannelMaterialDefinition& Material) const;

	//남은 재고가 없으면 nullptr. 재고는 실제로 쓸 때 줄어듦 (bReusable이면 줄지 않음)
	AChannelMaterialItem* TakeOutMaterial(const UChannelMaterialDefinition& Material, const FTransform& SpawnTransform);

	//채널 규칙이 지금 이 재료를 받아들이는지 여부
	bool CanUseMaterial(const UChannelMaterialDefinition& Material) const;

	//보관함의 From(월드)에서 재료를 꺼냄. 돌아가던 같은 재료가 있으면 그것을 도로 잡은 것으로 보고 그 자리에서 꺼냄
	AChannelMaterialItem* TakeOutStored(const UChannelMaterialDefinition& Material, const FTransform& From);

	//꺼내 든 물체를 보관함의 To(월드)로 돌려보냄. 재고에는 바로 들어가고, 보이는 수량에는 도착한 뒤 들어감
	void ReturnMaterialItem(AChannelMaterialItem& Item, const FTransform& To);

	//재료를 채널에 쓰고 물체를 놓을 자리로 보냄. 받아들이지 않으면 그대로 두고 false 반환
	virtual bool UseMaterialItem(AChannelMaterialItem& Item);

	//빈손으로 보충 지점을 조준했을 때 할 수 있는 일의 문구. 비어 있으면 할 일이 없음
	virtual FText GetBareHandPrompt() const { return FText::GetEmpty(); }

	//그 일을 지금 할 수 없는 이유. 할 수 있으면 비어 있음
	virtual FText GetBareHandBlockReason() const { return FText::GetEmpty(); }

	virtual float GetBareHandHoldTime() const { return 0.f; }

	//그 일이 다루는 물건의 이름. 누르는 동안 바뀌면 취소됨
	virtual FName GetBareHandSubject() const { return FName(); }

	//그 일의 이름 (StreamAction). 임무가 강조할 조작을 고를 때 사용
	virtual FName GetBareHandAction() const { return FName(); }

	virtual void InteractBareHand(AStreamPlayerCharacter& Interactor) {}

	//이 채널에서 한 행동을 셈 (StreamAction의 이름). 장비가 없으면 무시
	void RecordAction(FName Action);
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

	//공용 방송 카메라의 부품. 메시는 BP에서 지정하고, 자리는 PlaceCameraParts가 카메라에 맞춰 정함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UStaticMeshComponent> CameraTallyMesh;

	//방송 중에만 켜지는 표시등 둘레의 빛 번짐. 밝은 낮에도 붉은빛이 보이게 함
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UMaterialBillboardComponent> CameraTallyGlow;

	//방송 중에만 켜져 카메라 둘레를 붉게 물들이는 조명
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UPointLightComponent> CameraTallyLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UStaticMeshComponent> CameraHeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UStaticMeshComponent> CameraPoleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UStaticMeshComponent> CameraStandMesh;

	//카메라 받침이 서는 바닥의 높이 (스테이션 기준)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel|Camera", meta = (Units = "cm"))
	float CameraFloorHeight = 0.f;

	//빛 번짐 재질. 비우면 번짐 없이 표시등과 조명만 켜짐
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Channel|Camera")
	TObjectPtr<UMaterialInterface> CameraGlowMaterial;
#pragma endregion

#pragma region "Protected Functions"
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//머리·기둥·받침을 지금 카메라 자리에 맞춤. 게임 중에 카메라를 옮기면 다시 호출
	void PlaceCameraParts();

	//재료를 채널에 쓴 직후 호출. 상태는 이미 바뀌어 있음. 채널별 연출용
	virtual void OnMaterialUsed(const UChannelMaterialDefinition& Material) {}

	//쓴 재료의 물체를 손에서 놓을 자리로 보냄. OnMaterialUsed 뒤에 호출. 보낼 자리가 없는 채널은 바로 제거
	virtual void PutInPlace(AChannelMaterialItem& Item);

	//게임 안에서 저장을 불러온 직후 호출 (레벨은 다시 열리지 않음). 저장하지 않는 채널별 연출 값을 되돌리는 용도
	virtual void OnProgressLoaded() {}

	//채널이 열려 있지 않아도 장비의 상태를 돌려주고, 장비가 없으면 nullptr. 포인터는 보관하지 않고 쓸 때마다 다시 얻음
	const FChannelState* GetChannelState() const { return FindState(); }

	//채널별 조작이 상태를 바꿀 때 사용. 장비가 없으면 nullptr
	FChannelState* FindState() const;

	//장비가 있을 때만 호출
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

	//보관함으로 돌아가는 중인 재료
	TArray<TWeakObjectPtr<AChannelMaterialItem>> ReturningItems;

	//지금 화면에 나와 있는 이벤트. 같은 이벤트가 다시 시작된 경우는 끝나는 시각으로 구분
	FName ShownClipEventId;

	int32 ShownClipEndMinutes = 0;

	//연출이 끝나 스스로 사라진 액터는 다시 만들지 않음
	TWeakObjectPtr<AActor> ClipActor;

	bool bRegistered = false;

	FTimerHandle CameraTallyTimer;
#pragma endregion

#pragma region "Private Functions"
	//손에 들고 있는 재료인지 여부. 놓을 자리로 가는 중이면 이미 쓰거나 되돌린 것
	static bool IsTaken(const TWeakObjectPtr<AChannelMaterialItem>& Item);

	//방송 상태에 맞춰 카메라 표시등을 켜고 끔
	void RefreshCameraTally();

	//상점의 꾸미기 중 이 공간에 놓을 자리가 없는 것을 로그로 알림
	void CheckDecorSlots() const;

	//재고가 있고 채널 규칙이 받아들이면 쓰고 true 반환
	bool UseMaterial(const UChannelMaterialDefinition& Material);

	void DestroyClipActor();
#pragma endregion
};
