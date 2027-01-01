//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/Campfire/WoodChop.h"
#include "Components/BoxComponent.h"
#include "Interaction/StreamInteractable.h"
#include "ChoppingBlockComponent.generated.h"

class ACampfireStation;
class AChannelMaterialItem;
class UChannelMaterialDefinition;
class UFirewoodBlockDefinition;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

//움직이는 나무 조각 하나. 위치는 모두 그루터기 윗면 기준
USTRUCT()
struct FChopPieceMove
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	FTransform From;

	FTransform To;

	//음수면 아직 출발하지 않은 상태
	float Elapsed = 0.f;

	//0이면 멈춰 있음
	float Duration = 0.f;

	float ArcHeight = 0.f;

	//수평 이동이 끝나는 시점 (0~1). 1보다 작으면 목표 위에서 아래로 떨어짐
	float TravelEnd = 1.f;
};

//절단목을 올려 도끼로 패는 그루터기. 원점은 그루터기 윗면 가운데이고, 상자는 조준 영역이라 몸이나 물체를 막지 않음
//올려 둔 절단목은 다 팰 때까지 재고에 그대로 들어 있어, 패다가 저장해도 온전한 절단목으로 남음
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UChoppingBlockComponent : public UBoxComponent, public IStreamInteractable
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UChoppingBlockComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	virtual bool CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual float GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FText GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual bool ExecutesOnRelease_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual FName GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const override;
	virtual void Interact_Implementation(AStreamPlayerCharacter* Interactor) override;

	//올려 두고 아직 다 패지 않은 절단목. 없으면 nullptr
	const UFirewoodBlockDefinition* GetBlock() const { return IsCollecting() ? nullptr : Block.Get(); }

	//재고에는 들어갔지만 아직 보관함에 도착하지 않은 쪼갬목 수
	int32 GetFlyingCount(const UChannelMaterialDefinition& Firewood) const;

	//올려 둔 것과 연출을 모두 치움. 재고는 바꾸지 않음
	void Clear();
#pragma endregion

protected:
#pragma region "Protected Variables"
	//원점은 자루 끝, +Z가 도끼머리 쪽, +X가 날 쪽
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe")
	TObjectPtr<UStaticMesh> AxeMesh;

	//도끼 메시에서 날 가운데의 위치
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe")
	FVector AxeEdge = FVector(11., 0., 62.);

	//카메라 기준으로 평소에 든 자세
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe")
	FTransform AxeIdle = FTransform(FRotator(-20.f, -12.f, -8.f), FVector(50., 24., -48.));

	//카메라 기준으로 다 치켜든 자세
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe")
	FTransform AxeRaised = FTransform(FRotator(28.f, -4.f, 0.f), FVector(44., 10., -6.));

	//플레이어가 이 거리 안에 있을 때만 도끼를 듦
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe", meta = (ClampMin = "0", Units = "cm"))
	float AxeRange = 220.f;

	//도끼를 다 치켜드는 데 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe", meta = (ClampMin = "0.05", Units = "s"))
	float RaiseTime = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe", meta = (ClampMin = "0.05", Units = "s"))
	float SwingTime = 0.16f;

	//내려친 뒤 날이 박혀 있는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe", meta = (ClampMin = "0", Units = "s"))
	float StickTime = 0.22f;

	//땅에서 그루터기 윗면까지의 높이
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pieces", meta = (ClampMin = "0", Units = "cm"))
	float SurfaceHeight = 38.f;

	//떨어진 조각이 눕는 자리까지의 거리
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pieces", meta = (ClampMin = "0", Units = "cm"))
	float DropDistance = 42.f;

	//마지막 조각이 떨어진 뒤 보관함으로 옮기기 시작할 때까지의 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pieces", meta = (ClampMin = "0", Units = "s"))
	float CollectDelay = 0.7f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pieces", meta = (ClampMin = "0.05", Units = "s"))
	float CollectTime = 0.9f;

	//보관함으로 날아가는 포물선 높이. 그루터기 쪽 철망(108 cm)을 넘어야 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pieces", meta = (ClampMin = "0", Units = "cm"))
	float CollectArcHeight = 135.f;

	//보관함 위에 도착해 아래로 떨어지기 시작하는 시점 (0~1)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pieces", meta = (ClampMin = "0.1", ClampMax = "1"))
	float CollectTravelEnd = 0.65f;

	//갈라지지 않은 타격
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> StrikeSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> SplitSound;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<const UFirewoodBlockDefinition> Block;

	//Block이 손에서 그루터기까지 다 왔는지 여부
	bool bLanded = false;

	FWoodChop Chop;

	//가른 면의 방향(월드 수평각). 처음 금이 가거나 갈라질 때 치는 방향으로 정해짐
	float FrameYaw = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> WholePiece;

	//0 왼쪽, 1 오른쪽
	UPROPERTY(Transient)
	TArray<FChopPieceMove> Halves;

	//반쪽마다 둘씩. 0~1 왼쪽, 2~3 오른쪽
	UPROPERTY(Transient)
	TArray<FChopPieceMove> Quarters;

	//플레이어 카메라에 붙여 두고 쓸 때만 보임
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Axe;

	//내려치기 시작한 뒤 지난 시간. 음수면 치고 있지 않음
	float SwingElapsed = -1.f;

	bool bImpactDone = false;

	//내려칠 때 날이 닿는 곳과 도끼의 회전 (월드)
	FVector SwingTarget = FVector::ZeroVector;

	FQuat SwingRotation = FQuat::Identity;

	//조각을 치는 높이 (월드). 날이 여기까지 내려오면 맞은 것으로 봄
	double SwingImpactHeight = 0.;

	FVector2D SwingAim = FVector2D::ZeroVector;

	float SwingYaw = 0.f;

	//옮기는 중인 쪼갬목
	UPROPERTY(Transient)
	TObjectPtr<const UChannelMaterialDefinition> FlyingFirewood;

	//옮기기 시작할 때까지 남은 시간. 음수면 기다리지 않음
	float CollectCountdown = -1.f;
#pragma endregion

#pragma region "Private Functions"
	ACampfireStation* GetStation() const;

	//플레이어가 이 채널의 절단목을 들고 있으면 반환
	AChannelMaterialItem* GetCarriedBlock(const AStreamPlayerCharacter* Interactor) const;

	//쪼갠 조각이 아직 치워지지 않아 다음 절단목을 올릴 수 없는 상태인지 여부
	bool IsCollecting() const { return FlyingFirewood != nullptr; }

	bool IsSwinging() const { return SwingElapsed >= 0.f; }

	double GetBlockRadius() const;

	double GetBlockHeight() const;

	//올린 뒤 보관함이 차서 팰 수 없으면 절단목을 도로 들 수 있음
	bool CanTakeBack() const;

	void TakeBack(AStreamPlayerCharacter& Interactor);

	//규칙만 먼저 바꿈. 절단목은 손에서 옮겨 온 뒤 LandBlock에서 보임
	void PlaceBlock(const UFirewoodBlockDefinition& NewBlock, float Yaw);

	void LandBlock();

	void StartSwing(const AStreamPlayerCharacter& Interactor);

	//날이 나무에 닿은 순간의 처리
	void Impact();

	//지금 규칙 상태에 맞는 조각만 보이게 하고 제자리에 놓음. 이미 떨어진 조각은 건드리지 않음
	void ShowPieces();

	void SplitBlock();

	void SplitHalf(int32 Half);

	void StartCollecting();

	void UpdateSwing(float DeltaTime);

	void UpdateAxe(float DeltaTime);

	void UpdatePieces(float DeltaTime);

	//그루터기 윗면 기준으로 갈라진 방향의 좌표계
	FQuat GetFrameRotation() const;

	//갈라져 벌어진 반쪽이 서는 자리
	FTransform GetHalfPose(int32 Half) const;

	//반쪽 자리에서 Tilt만큼 바깥으로 기운 4분의 1 조각의 자리
	FTransform GetQuarterPose(const FTransform& HalfPose, int32 Side, float Tilt) const;

	UStaticMeshComponent* MakePiece();

	void ShowPiece(UStaticMeshComponent& Piece, UStaticMesh* PieceMesh, const FTransform& Pose) const;

	void MovePiece(FChopPieceMove& Piece, const FTransform& To, float Duration, float ArcHeight, float Delay = 0.f, float TravelEnd = 1.f) const;

	void PlaySound(USoundBase* Sound, float Volume = 1.f) const;
#pragma endregion
};
