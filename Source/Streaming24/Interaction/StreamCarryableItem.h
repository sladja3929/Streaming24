// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreamCarryableItem.generated.h"

class UStaticMeshComponent;

//플레이어가 손에 드는 물체. 바닥에 내려놓을 수 없고, 꺼낸 곳에 되돌리거나 목적지에 쓰면 제거됨. 종류별 외형은 BP에서 지정
//꺼낸 자리에서 손으로, 손에서 놓을 자리로 짧게 옮겨 가는 모습은 여기서 맡고, 규칙은 옮기기 시작할 때 이미 끝나 있음
UCLASS()
class STREAMING24_API AStreamCarryableItem : public AActor
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AStreamCarryableItem();

	//액터 스케일을 적용한 메시 로컬 바운드 (루트가 메시라 액터 로컬과 동일)
	FBox GetScaledLocalBounds() const;

	virtual void Tick(float DeltaSeconds) override;

	//손에 붙은 직후에 호출. 지금 있는 자리에서 손으로 옮겨 오기 시작
	virtual void OnPickedUp();

	//손에서 놓고 To(월드)로 옮겨 간 뒤 스스로 제거됨. bWait면 도착해도 남아 있고 놓게 한 쪽이 제거
	void LeaveHand(const FTransform& To, bool bWait = false);

	//손에서 놓고 To(월드) 위로 옮긴 뒤 내려놓고 스스로 제거됨. 크기도 To의 배율에 맞춰 감
	//먼 곳일수록 오래 걸려, 던지지 않고 손으로 옮기는 빠르기를 유지
	void PutDown(const FTransform& To);

	//옮겨 가는 동안 놓을 자리를 바꿈 (월드, 스케일 포함)
	void SetLeaveTarget(const FTransform& To)
	{
		MoveTo = To;
		ScaleTo = To.GetScale3D();
	}

	//손을 떠나 놓을 자리로 가는 중인지 여부. 든 물건이나 꺼내 둔 재료로 세지 않음
	bool IsLeaving() const { return bLeaving; }

	bool HasArrived() const { return bLeaving && MoveAlpha >= 1.f; }

	//화면 가운데 아래에 표시할 이름. 앞뒤처럼 모습을 구분할 말이 있으면 붙임. 없으면 비움
	virtual FText GetHeldName() const { return FText::GetEmpty(); }

	//들고 있는 동안 할 수 있는 조작. "[키] 행동 [키] 행동" 형식이며 왼쪽 아래 목록에 조작마다 한 줄로 표시. 없으면 비움
	virtual FText GetHeldHint() const { return FText::GetEmpty(); }

	//지금은 할 수 없는 조작 안내. 목록 끝에 회색으로 표시. 없으면 비움
	virtual FText GetDisabledHint() const { return FText::GetEmpty(); }

	//든 채로 뒤집기
	virtual void TurnOver() {}

	//든 채로 쓰는 상태로 들어감 (EndUse까지 시점이 고정되고 마우스가 MoveUse로 전달됨). 쓸 수 없으면 false 반환
	virtual bool BeginUse() { return false; }

	//쓰는 상태에서 쓰기 버튼을 누르거나 뗌. BeginUse 직후에는 뗀 상태
	virtual void SetUsePressed(bool bPressed) {}

	//쓰기 버튼을 누르지 않아도 호출. Delta는 화면 기준 오른쪽과 위쪽
	virtual void MoveUse(const FVector2D& Delta) {}

	virtual void EndUse() {}

	//쓰는 상태에서 할 일이 끝났다는 알림. 받는 쪽이 EndUse를 호출
	FSimpleDelegate OnUseFinished;

	//손을 떠나기 시작한 순간
	FSimpleDelegate OnLeftHand;

	//놓을 자리에 도착해 제거되기 직전
	FSimpleDelegate OnArrived;
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry")
	TObjectPtr<UStaticMeshComponent> Mesh;

	//손에 들었을 때 카메라 기준 회전. 중심 위치는 회전과 관계없이 유지
	UPROPERTY(EditDefaultsOnly, Category = "Carry")
	FRotator HeldRotation = FRotator::ZeroRotator;

	//손으로 옮겨 오거나 놓을 자리로 가는 데 걸리는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0.05", Units = "s"))
	float CarryTime = 0.3f;

	//내려놓을 때 손에서 자리까지 옮기는 평균 빠르기
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "10", Units = "cm/s"))
	float PutDownSpeed = 110.f;

	//내려놓을 자리 위로 먼저 옮겨 가는 높이
	UPROPERTY(EditDefaultsOnly, Category = "Carry", meta = (ClampMin = "0", Units = "cm"))
	float PutDownLift = 22.f;
#pragma endregion

#pragma region "Protected Functions"
	//손에 든 메시의 자리 (드는 기준점 기준). 피벗이 바닥에 있어도 메시 중심이 기준점에 옴
	virtual FTransform GetHeldPose() const;

	//꺼낸 자리와 놓을 자리에 맞출 부분의 자리 (드는 기준점 기준). 보통은 메시 자신
	virtual FTransform GetGripPose() const { return GetHeldPose(); }

	//손을 떠나기 직전. 하던 연출을 끝낸 모습으로 맞추는 용도
	virtual void OnLeavingHand() {}
#pragma endregion

private:
#pragma region "Private Variables"
	//옮기기 시작한 자리. 손으로 올 때는 드는 기준점 기준, 놓으러 갈 때는 월드
	FTransform MoveFrom;

	FTransform MoveTo;

	//놓으러 갈 때 맞출 부분을 기준으로 한 메시의 자리
	FTransform MeshFromGrip;

	//옮기는 진행 (0~1)
	float MoveAlpha = 1.f;

	//이번에 놓을 자리로 가는 데 걸리는 시간
	float LeaveTime = 0.f;

	//내려놓을 때의 처음 배율과 마지막 배율
	FVector ScaleFrom = FVector::OneVector;

	FVector ScaleTo = FVector::OneVector;

	bool bLeaving = false;

	bool bPuttingDown = false;

	bool bWaitAtTarget = false;
#pragma endregion

#pragma region "Private Functions"
	void PlaceInHand();

	void UpdateLeave(float DeltaSeconds);

	//옮기는 진행에 맞는 자리
	FTransform BlendMove(const FTransform& To) const;

	//놓을 자리 위로 옮긴 뒤 아래로 내리는 자리
	FTransform BlendPutDown() const;
#pragma endregion
};
