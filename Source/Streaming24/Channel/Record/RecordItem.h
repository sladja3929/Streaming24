//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/Record/RecordCleanMask.h"
#include "RecordItem.generated.h"

class ARecordStation;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

//손에 든 레코드 1장. 판만 들고 있는 동안 앞뒤로 뒤집고 보이는 면을 닦음. 보이는 면이 그대로 기계에 올라감
//재킷을 받침대에 세우기 전까지는 판이 재킷 안에 들어 있어 가장자리만 보이고, 뒤집거나 닦을 수 없음
//재킷을 세우거나 씌우면 받침대와 판 사이를 오가는 모습은 이 액터의 메시가 맡고, 다 온 뒤에 받침대의 재킷이 보임
UCLASS()
class STREAMING24_API ARecordItem : public AChannelMaterialItem
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	ARecordItem();

	virtual void InitializeMaterial(AChannelStation& InStation, const UChannelMaterialDefinition& InMaterial) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void OnPickedUp() override;
	virtual FText GetHeldName() const override;
	virtual FText GetHeldHint() const override;
	virtual FText GetDisabledHint() const override;
	virtual void TurnOver() override;
	virtual bool BeginUse() override;
	virtual void SetUsePressed(bool bPressed) override;
	virtual void MoveUse(const FVector2D& Delta) override;
	virtual void EndUse() override;

	//뒷면이 플레이어를 보고 있는지 여부
	bool IsBackSide() const { return bBackSide; }

	void SetBackSide(bool bInBackSide);

	//판의 자리 (월드)
	const FTransform& GetDiscTransform() const;

	UMaterialInterface* GetDustMaterial() const { return DustMaterial; }

	//벗긴 재킷이 아직 받침대에 닿지 않았는지 여부
	bool IsJacketOnWay() const { return JacketAlpha > 0.f && !IsLeaving(); }

	float GetJacketTime() const { return JacketTime; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	//재질 칸 0은 비닐, 1은 라벨
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	//닦는 도구. 바닥이 원점이고 위쪽이 +Z. 닦는 동안만 보임
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> BrushMesh;

	//판 위에 덧그리는 먼지. DustMask(텍스처)와 Dust(0~1) 파라미터를 씀. 비우면 먼지가 보이지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> DustMaterial;

	//한 면을 다 닦은 순간 먼지 대신 잠깐 덧그리는 반짝임. Shine(0~1, 진행)과 Back(뒷면이면 1) 파라미터를 씀. 비우면 나오지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> ShineMaterial;

	//판만 들고 있을 때의 자리 (드는 기준점 기준). 판의 위쪽 면(+Z)이 플레이어를 봄
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FTransform DiscHeld = FTransform(FRotator(78., 0., 0.), FVector(-10., 0., 3.));

	//재킷 안에 든 판의 자리 (드는 기준점 기준). 재킷 두께 가운데에 놓이고 오른쪽 가장자리만 재킷 밖으로 나옴
	//HeldRotation의 기울기를 바꾸면 이 각도도 함께 바꿔야 판이 재킷 면을 뚫지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FTransform DiscInJacket = FTransform(FRotator(78., 0., 0.), FVector(0.1, 4., 0.));

	//닦는 동안 판의 자리 (드는 기준점 기준). 화면 가운데
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FTransform DiscCleaning = FTransform(FRotator(90., 0., 0.), FVector(-10., -22., 20.));

	//닦는 자리로 옮기거나 뒤집는 데 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.05", Units = "s"))
	float MoveTime = 0.3f;

	//재킷이 받침대와 판 사이를 오가는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.05", Units = "s"))
	float JacketTime = 0.55f;

	//재킷에 판이 들어가기 시작하는 자리 (다 씌운 자리에서 화면 왼쪽으로 떨어진 거리). 재킷 폭보다 커야 판과 겹치지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0", Units = "cm"))
	float JacketSlide = 33.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0.1", Units = "cm"))
	float BrushRadius = 3.5f;

	//시점 입력 1에 도구가 움직이는 거리. 마우스를 1cm쯤 움직이면 판 가운데에서 끝까지 가는 정도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0.01", Units = "cm"))
	float BrushSpeed = 0.6f;

	//문지르지 않을 때 도구가 판에서 떠 있는 높이
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0", Units = "cm"))
	float BrushHover = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0", Units = "cm"))
	float LabelRadius = 5.f;

	//먼지가 이만큼 이하면 깨끗한 면으로 보고 닦지 않음. 먼지는 게임 시간 1분마다 쌓이므로 0이면 닦자마자 다시 닦을 수 있게 됨
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0", ClampMax = "1"))
	float CleanDust = 0.02f;

	//어느 한 면의 먼지가 이만큼 이상인 판을 들면 먼지 쌓인 판을 든 것으로 셈
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0", ClampMax = "1"))
	float DustyLevel = 0.4f;

	//다 닦은 뒤 반짝임이 이어지는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0.1", Units = "s"))
	float ShineTime = 0.9f;
#pragma endregion

#pragma region "Protected Functions"
	virtual FTransform GetHeldPose() const override;
	virtual FTransform GetGripPose() const override;
	virtual void OnLeavingHand() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//앞면과 뒷면에서 닦은 자리
	FRecordCleanMask Masks[2];

	//닦기 시작할 때의 먼지. 다 닦으면 이만큼 줄어듦
	float StartDust[2] = { 0.f, 0.f };

	//한 번이라도 닦아 Masks가 유효한지 여부
	bool bMaskStarted[2] = { false, false };

	bool bBackSide = false;

	bool bCleaning = false;

	//닦는 중인 면을 다 닦아 반짝임만 끝나면 닦기를 끝낼지 여부
	bool bFinished = false;

	//도구를 판에 대고 문지르는 중인지 여부. 아니면 도구만 움직임
	bool bRubbing = false;

	//0은 들고 있는 자리, 1은 닦는 자리
	float CleanAlpha = 0.f;

	//0은 앞면, 1은 뒷면이 보이는 상태
	float TurnAlpha = 0.f;

	//0은 받침대에 세운 상태, 1은 판에 씌운 상태
	float JacketAlpha = 0.f;

	//받침대에 세운 재킷의 자리 (월드). 씌우기 시작하면 받침대에서 이미 빠져 있으므로 판만 든 동안 기억해 둠
	FTransform JacketOnStand;

	//재킷이 아니라 판을 꺼낸 자리와 놓을 자리에 맞추는지 여부
	bool bGripDisc = false;

	//화면 기준 도구의 자리 (판 중심에서 오른쪽, 위쪽)
	FVector2D Brush = FVector2D::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DustTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DustInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShineInstance;

	//반짝임의 진행 (0~1). 음수면 나오지 않는 상태
	float ShineAlpha = -1.f;
#pragma endregion

#pragma region "Private Functions"
	ARecordStation* GetRecordStation() const;

	//판이 재킷 안에 있는지 여부
	bool IsInJacket() const;

	//보이는 면이 닦을 것 없이 깨끗한지 여부. 닦다 만 면은 남은 먼지가 적어도 false
	bool IsSideClean() const;

	float GetDiscRadius() const;

	//화면 기준 자리를 판 메시의 로컬 XY로 바꿈
	FVector2D ToDisc(const FVector2D& Screen) const { return FVector2D(Screen.Y, bBackSide ? -Screen.X : Screen.X); }

	//도구를 옮기고, 판에 대고 있으면 지나간 자리를 닦음
	void MoveBrush(const FVector2D& Delta);

	//재킷이 받침대에서 판 옆까지 온 정도(X)와 거기서 판을 덮은 정도(Y) (각각 0~1)
	FVector2D GetJacketProgress() const;

	//재킷이 판을 조금이라도 덮고 있는지 여부. 그동안 판을 돌리거나 솔을 대면 재킷을 뚫음
	bool IsDiscCovered() const { return GetJacketProgress().Y > 0.; }

	//재킷과 뒤집기, 닦기를 모두 반영한 판의 자리 (드는 기준점 기준)
	FTransform GetDiscPose() const;

	//재킷이 보일지 정하고 판을 재킷 기준 자리에 둠
	void PlaceDisc();

	void PlaceBrush();

	//보이는 면의 먼지를 판 위에 그림
	void RefreshDust();

	//지금 판에 그릴 먼지 (0~1). 닦다 만 면은 닦은 자리를 따로 그리므로 닦기 시작할 때의 값
	float GetDrawnDust() const;

	//보이는 면에 반짝임을 한 번 보여 줌
	void StartShine();

	void UpdateShine(float DeltaSeconds);

	//반짝임을 끝내고 먼지를 다시 그림
	void StopShine();
#pragma endregion
};
