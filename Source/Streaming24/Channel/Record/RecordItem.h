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

//손에 든 레코드 1장. 들고 있는 동안 앞뒤로 뒤집고 보이는 면을 닦음. 보이는 면이 그대로 기계에 올라감
//재킷은 받침대에 세우기 전까지만 함께 들고, 내려놓으면 재킷에 넣어 둔 모습이 됨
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
	virtual void OnPutDown() override;
	virtual FText GetHeldHint() const override;
	virtual void TurnOver() override;
	virtual bool BeginUse() override;
	virtual void MoveUse(const FVector2D& Delta) override;
	virtual void EndUse() override;
	virtual float GetUseProgress() const override;

	//뒷면이 플레이어를 보고 있는지 여부
	bool IsBackSide() const { return bBackSide; }

	void SetBackSide(bool bInBackSide);

	//재킷을 받침대에 세웠는지에 맞춰 손에 든 모습을 바꿈
	void RefreshLook();
#pragma endregion

protected:
#pragma region "Protected Variables"
	//재질 칸 0은 비닐, 1은 라벨. 손에 들었을 때만 보임
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	//닦는 도구. 바닥이 원점이고 위쪽이 +Z. 닦는 동안만 보임
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> BrushMesh;

	//판 위에 덧그리는 먼지. DustMask(텍스처)와 Dust(0~1) 파라미터를 씀. 비우면 먼지가 보이지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialInterface> DustMaterial;

	//들고 있을 때 판의 자리 (드는 기준점 기준). 판의 위쪽 면(+Z)이 플레이어를 봄
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FTransform DiscHeld = FTransform(FRotator(78., 0., 0.), FVector(-10., 0., 3.));

	//닦는 동안 판의 자리 (드는 기준점 기준). 화면 가운데
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FTransform DiscCleaning = FTransform(FRotator(90., 0., 0.), FVector(-10., -22., 20.));

	//닦는 자리로 옮기거나 뒤집는 데 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.05", Units = "s"))
	float MoveTime = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0.1", Units = "cm"))
	float BrushRadius = 3.5f;

	//시점 입력 1에 도구가 움직이는 거리
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0.01", Units = "cm"))
	float BrushSpeed = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Clean", meta = (ClampMin = "0", Units = "cm"))
	float LabelRadius = 5.f;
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

	//0은 들고 있는 자리, 1은 닦는 자리
	float CleanAlpha = 0.f;

	//0은 앞면, 1은 뒷면이 보이는 상태
	float TurnAlpha = 0.f;

	//화면 기준 도구의 자리 (판 중심에서 오른쪽, 위쪽)
	FVector2D Brush = FVector2D::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DustTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DustInstance;
#pragma endregion

#pragma region "Private Functions"
	ARecordStation* GetRecordStation() const;

	bool IsHeld() const;

	float GetDiscRadius() const;

	//화면 기준 자리를 판 메시의 로컬 XY로 바꿈
	FVector2D ToDisc(const FVector2D& Screen) const { return FVector2D(Screen.Y, bBackSide ? -Screen.X : Screen.X); }

	void PlaceDisc();

	void PlaceBrush();

	//보이는 면의 먼지를 판 위에 그림
	void RefreshDust();
#pragma endregion
};
