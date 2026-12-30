//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "FireStarterComponent.generated.h"

class ACampfireStation;
class AStreamPlayerCharacter;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

//불 붙이기 연출. 화로를 누르고 있는 동안 가스 토치를 들어 장작에 불줄기를 대고, 장작에 옮겨붙는 모습을 누른 정도에 맞춤
//시간을 채우는 것과 붙이는 것은 상호작용과 스테이션이 맡음. 원점은 불줄기를 대는 자리
UCLASS(ClassGroup = (Streaming24), meta = (BlueprintSpawnableComponent))
class STREAMING24_API UFireStarterComponent : public USceneComponent
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UFireStarterComponent();

	//든 토치의 자세 갱신. 카메라가 이번 프레임의 자리를 잡은 뒤에 돌아야 시점을 돌려도 밀리지 않음
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	//스테이션이 매 틱 부름. bCanIgnite는 불이 꺼져 있고 지금 붙일 수 있는지 여부
	void Advance(float DeltaTime, bool bCanIgnite);

	//토치와 옮겨붙던 불을 바로 없앰
	void Clear();

	//누르고 있어야 하는 시간 (초)
	float GetHoldTime() const { return HoldTime; }

	//옮겨붙는 불 때문에 숯불이 달아오른 정도 (0~1)
	float GetGlow() const { return 0.7f * Catch; }

	//장작에 옮겨붙는 불꽃의 세기 (0~1)
	float GetFlame() const { return CatchFlame * Catch; }

	//모닥불 연기가 한창일 때가 1
	float GetSmoke() const { return 0.6f * Catch; }

	float GetSparks() const { return 0.35f * Jet * Catch; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.5", Units = "s"))
	float HoldTime = 2.f;

	//원점은 화구 끝, +X가 불이 나가는 쪽, 가스통은 -Z 쪽
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch")
	TObjectPtr<UStaticMesh> TorchMesh;

	//원점은 화구 끝, +X가 불이 나가는 쪽
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch")
	TObjectPtr<UStaticMesh> JetMesh;

	//카메라 기준으로 토치를 꺼내고 넣는 자리와 방향
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch")
	FTransform StowedPose = FTransform(FRotator(-10.f, -20.f, 0.f), FVector(55., 26., -48.));

	//불을 댈 때 원점에서 화구 끝까지의 거리
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0", Units = "cm"))
	float TouchDistance = 30.f;

	//불을 댈 때 아래로 숙이는 각도와, 플레이어 정면에서 오른쪽으로 비껴 서는 각도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch")
	float TouchPitch = -42.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch")
	float TouchYaw = -70.f;

	//토치를 들어 장작에 대는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.05", Units = "s"))
	float RaiseTime = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.05", Units = "s"))
	float LowerTime = 0.3f;

	//다 옮겨붙었을 때의 불꽃 세기. 붙은 직후 모닥불의 세기(IgniteFlame)와 비슷해야 이어져 보임
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0", ClampMax = "1"))
	float CatchFlame = 0.45f;

	//도중에 놓았을 때 옮겨붙던 불이 사그라드는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0.05", Units = "s"))
	float FadeTime = 0.8f;

	//불줄기가 둘레를 비추는 밝기 (밤 기준). 단위와 시간대 배율은 모닥불 불빛과 같음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Torch", meta = (ClampMin = "0"))
	float JetLightIntensity = 1.2f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

private:
#pragma region "Private Variables"
	//플레이어 카메라에 붙여 두고 쓸 때만 보임
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Torch;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> JetPart;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> JetLight;

	//토치를 든 정도. 0이면 넣어 둔 상태, 1이면 장작에 댄 상태
	float Raise = 0.f;

	//불줄기의 세기 (0~1)
	float Jet = 0.f;

	//장작에 옮겨붙은 정도 (0~1)
	float Catch = 0.f;
#pragma endregion

#pragma region "Private Functions"
	const ACampfireStation* GetStation() const;

	//화면이 열려 있거나 짐을 들고 있으면 nullptr
	AStreamPlayerCharacter* GetFreePlayer() const;

	//빈손으로 화로를 누르고 있는 정도 (0~1)
	float GetHoldProgress() const;

	//든 정도와 불줄기 세기를 토치 모습에 반영
	void ShowTorch();

	//장작에 불을 댄 자세 (카메라 기준)
	FTransform GetTouchPose(const FTransform& Camera) const;

	UStaticMeshComponent* MakePart(UStaticMesh* Mesh) const;
#pragma endregion
};
