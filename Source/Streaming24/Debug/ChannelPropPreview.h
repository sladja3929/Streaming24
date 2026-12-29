//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChannelPropPreview.generated.h"

class UMaterialInterface;
class UStaticMesh;

//소품 한 단계를 이루는 메시 하나
USTRUCT(BlueprintType)
struct FChannelPropPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	TObjectPtr<UStaticMesh> Mesh;

	//액터 기준 자리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	FTransform Transform;

	//유리·물·발광 덮개는 끔
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	bool bCastShadow = true;

	//방송 중 표시등. 재질의 Custom Primitive Data 0번(On)으로 켜고 끔
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	bool bOnAir = false;
};

//소품에 딸린 조명 하나
USTRUCT(BlueprintType)
struct FChannelPropLight
{
	GENERATED_BODY()

	//액터 기준 위치
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	FVector Location = FVector::ZeroVector;

	//아래를 비추는 면 조명의 가로(액터 X)와 세로(액터 Y). 0이면 점 조명
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview", meta = (Units = "cm"))
	FVector2D Size = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview", meta = (ClampMin = "0", Units = "cd"))
	float Candelas = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview", meta = (ClampMin = "1", Units = "cm"))
	float Radius = 160.f;

	//방송 중에만 켬. 점 조명이면 Candelas는 단위 없는 밝기로 쓰임(거리 제곱 감쇠를 쓰지 않음)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	bool bOnAir = false;

	//조명 자리의 빛 번짐. 비우면 만들지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview", meta = (ClampMin = "0", Units = "cm"))
	float GlowRadius = 12.f;
};

USTRUCT(BlueprintType)
struct FChannelPropStage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	TArray<FChannelPropPart> Parts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	TArray<FChannelPropLight> Lights;
};

//임시: 아직 구현하지 않은 채널의 소품을 레벨에 놓고 단계별 모습을 보는 액터. F9 패널의 "소품(임시)" 탭에서 단계를 바꿈
//에디터·PIE 전용. 컴포넌트를 OnConstruction에서만 만들고 레벨에 저장하지 않아 패키지 빌드에서는 아무것도 나오지 않음
//채널 시스템·구매 기록·저장과 연결되어 있지 않음. 채널을 구현하면 레벨의 액터와 이 클래스, 패널 탭을 함께 삭제
UCLASS()
class STREAMING24_API AChannelPropPreview : public AActor
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	AChannelPropPreview();

	virtual void OnConstruction(const FTransform& Transform) override;

	//1부터. 0이면 모두 숨김. 저장하지 않으며 플레이를 다시 시작하면 레벨에 저장된 값
	UFUNCTION(BlueprintCallable, Category = "Preview")
	void SetStage(int32 NewStage);

	//방송 중 표시를 켜고 끔. 저장하지 않음
	UFUNCTION(BlueprintCallable, Category = "Preview")
	void SetOnAir(bool bNewOnAir);

	bool IsOnAir() const { return bOnAir; }

	//방송 중 표시가 달린 소품인지
	bool HasOnAirSign() const;

	int32 GetStage() const { return Stage; }

	int32 GetStageCount() const { return Stages.Num(); }

	const FText& GetDisplayName() const { return DisplayName; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	//패널에 표시하는 이름
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview")
	TArray<FChannelPropStage> Stages;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preview", meta = (ClampMin = "0"))
	int32 Stage = 1;
#pragma endregion

private:
#pragma region "Private Variables"
	//방송 상태가 없는 임시 소품이라 켠 모습을 기본으로 보임
	bool bOnAir = true;
#pragma endregion

#pragma region "Private Functions"
	//단계 표시를 달아 컴포넌트를 붙임
	void AddStageComponent(USceneComponent& Component, int32 StageIndex);

	//지금 단계의 컴포넌트만 보이고 부딪히게 함
	void ApplyStage();
#pragma endregion
};
