//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelStation.h"
#include "RecordStation.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialRefillComponent;
class UMaterialStorageComponent;
class URecordDefinition;
class UStaticMesh;
class UStaticMeshComponent;

//판을 바꾸는 연출의 단계
enum class ERecordSwapPhase : uint8
{
	None,
	TakeOff,
	PutOn
};

//판을 트는 기계 하나의 움직이는 부품 자리. 위치는 모두 기계 본체 기준이며 값은 record_kit.json과 같음
USTRUCT(BlueprintType)
struct FRecordMachine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FVector PlatterLocation = FVector(-4.5, 0., 7.);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FVector DiscLocation = FVector(-4.5, 0., 9.3);

	//톤암 받침축. 거치대에 놓인 각도가 0
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FVector ArmLocation = FVector(14.5, -9.29, 10.92);

	//바늘이 판의 첫 홈에 놓이는 각도
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (Units = "deg"))
	float ArmStartYaw = 25.63f;

	//바늘이 마지막 홈에 놓이는 각도
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (Units = "deg"))
	float ArmEndYaw = 48.96f;
};

//레코드판 채널 공간. 남은 재생 시간에 맞춰 판과 톤암을 움직이고, 판 교체와 책장의 재고를 보여 줌
//진행 상태는 바꾸지 않고 읽기만 함
UCLASS()
class STREAMING24_API ARecordStation : public AChannelStation
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	ARecordStation();

	virtual void Tick(float DeltaSeconds) override;
#pragma endregion

protected:
#pragma region "Protected Variables"
	//기계 본체. 레코드를 들고 조준하면 판을 바꿈
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialRefillComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> PlatterMesh;

	//재질 칸 0은 비닐, 1은 라벨
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> ArmMesh;

	//틀고 있는 판의 재킷을 세워 두는 받침대
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> StandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> JacketMesh;

	//책장에 놓는 칸막이. 칸은 채널 정의의 Materials 순서대로 왼쪽부터
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Shelf")
	TObjectPtr<UStaticMeshComponent> ShelfRackMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	FRecordMachine Machine;

	//남은 재생 시간으로 쓰는 게이지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0"))
	int32 PlayGaugeIndex = 0;

	//가득 찬 게이지 동안 판을 되풀이하는 횟수. 톤암이 이 횟수만큼 안쪽까지 갔다가 돌아옴
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "1"))
	int32 RepeatCount = 4;

	//33과 1/3 rpm
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0"))
	float SpinDegreesPerSecond = 200.f;

	//멈춘 플래터가 제 속도가 되거나 다시 멈추기까지 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.1", Units = "s"))
	float SpinUpTime = 1.6f;

	//톤암을 옮길 때 드는 각도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0", Units = "deg"))
	float ArmLiftAngle = 3.f;

	//톤암을 들거나 내리는 데 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.1", Units = "s"))
	float ArmLiftTime = 0.7f;

	//든 톤암이 1초에 도는 각도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "1"))
	float ArmSwingSpeed = 24.f;

	//판을 치우거나 새로 올리는 데 각각 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.1", Units = "s"))
	float SwapTime = 1.1f;

	//치운 판이 향하는 곳 (기계 기준). 방송 화면 밖이어야 사라지는 순간이 보이지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FVector DiscSwapOffset = FVector(45., 35., 30.);

	//치운 재킷이 향하는 곳 (받침대 기준). 방송 화면 밖
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FVector JacketSwapOffset = FVector(0., 45., 92.);

	//받침대에 세운 재킷의 자리 (받침대 기준)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	FTransform JacketOnStand = FTransform(FQuat(0.13917, 0., 0., 0.99027), FVector(0., 1.8, 1.6));

	//칸 하나의 폭
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "0.1", Units = "cm"))
	float ShelfSlotPitch = 2.97f;

	//칸 가운데에 꽂은 재킷의 자리 (칸막이 가운데 칸 기준)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf")
	FTransform JacketInSlot = FTransform(FRotator(0., -90., 0.), FVector(0., 0.1, 0.16));

	//한 칸에 보여 주는 재킷 수의 상한. 재고가 더 많아도 칸을 넘지 않게 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "1"))
	int32 MaxJacketsPerSlot = 5;

	//칸에 꽂은 재킷 사이의 간격
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "0", Units = "cm"))
	float ShelfJacketGap = 0.46f;

	//칸마다 조준을 받는 보이지 않는 상자. 한 변이 100인 상자 메시
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf")
	TObjectPtr<UStaticMesh> ShelfPickMesh;
#pragma endregion

#pragma region "Protected Functions"
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void OnMaterialUsed(const UChannelMaterialDefinition& Material) override;
	virtual void OnProgressLoaded() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//지금 기계에 보이는 판. 교체 연출 동안에는 상태보다 늦게 바뀜
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> ShownRecord;

	//채널 정의의 Materials와 같은 순서. 레코드가 아닌 항목은 nullptr
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> ShelfJackets;

	//칸마다 보여 주고 있는 재킷 수
	TArray<int32> ShownStocks;

	ERecordSwapPhase SwapPhase = ERecordSwapPhase::None;

	//0은 기계와 받침대 위, 1은 화면 밖
	float SwapAlpha = 0.f;

	//같은 장르의 새 판으로 바꿀 때도 연출을 보여 주기 위한 요청
	bool bSwapRequested = false;

	//지금 상태에서 바로 시작했는지 여부. false면 다음 갱신에서 연출 없이 맞춤
	bool bStarted = false;

	float SpinSpeed = 0.f;

	float SpinAngle = 0.f;

	float ArmYaw = 0.f;

	//0은 내린 상태, 1은 든 상태
	float ArmLift = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void BuildShelf();

	//화면 강제 값을 반영한 남은 재생 시간 (0~1)
	float GetPlayGauge() const;

	//화면 강제 값을 반영한 판
	const URecordDefinition* FindWantedRecord() const;

	void ApplyRecord(const URecordDefinition* Record);

	//되풀이까지 반영해 바늘이 있어야 할 각도
	float GetPlayYaw(float Gauge) const;

	void StartFromState();

	void UpdateSwap(float DeltaSeconds);

	void UpdateMachine(float DeltaSeconds);

	void UpdateShelf();

	//판과 재킷을 SwapAlpha에 맞는 자리에 둠
	void PlaceSwapMeshes();

	void PlaceMachineParts();

	//도는 동안은 겉모양이 같아 그림자를 다시 그리지 않고, 판을 옮기는 동안만 다시 그림
	void SetDiscShadowMoving(bool bMoving);
#pragma endregion
};
