//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/AccentLight.h"
#include "Channel/ChannelStation.h"
#include "RecordStation.generated.h"

class ARecordItem;
class UDecorSlotComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialRefillComponent;
class UPointLightComponent;
class URecordBehavior;
class URecordDefinition;
class URecordMusicComponent;
class URecordShelfComponent;
class URecordStandComponent;
class UShopItemDefinition;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

//판을 바꾸는 연출의 단계
enum class ERecordSwapPhase : uint8
{
	None,
	TakeOff,
	PutOn,
	//기계가 판을 들어 뒤집음
	Flip
};

//기계에 넣은 판의 상태
enum class ERecordDiscStatus : uint8
{
	//기계에 없음
	None,
	Playing,
	//차례를 기다림
	Waiting,
	//다 틀었거나 멈춤
	Finished
};

//판을 자동으로 뒤집는 장치. 집게가 판 테두리를 물고 올라가 X축으로 반 바퀴 돌린 뒤 내려놓음
//값은 machine_kit.json의 flipper와 같음
USTRUCT(BlueprintType)
struct FRecordFlipper
{
	GENERATED_BODY()

	//위아래로만 움직이는 부품. 피벗은 Axis
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> LiftMesh;

	//판과 함께 도는 고리. 비우면 뒤집는 장치가 없는 기계
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> RingMesh;

	//고리 양쪽에 하나씩 쓰는 집게
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> GripMesh;

	//판이 도는 중심 (데크 기준). 플래터에 놓인 판의 두께 가운데
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FVector Axis = FVector(-4.5, 0., 9.41);

	//뒤집기 전에 들어 올리는 높이
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "cm"))
	float Rise = 19.5f;

	//집게가 판에서 물러나 있는 거리
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "cm"))
	float GripStroke = 0.75f;

	//집게가 물거나 놓는 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.05", Units = "s"))
	float GripTime = 0.4f;

	//들어 올리거나 내려놓는 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.05", Units = "s"))
	float RiseTime = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.05", Units = "s"))
	float TurnTime = 1.8f;

	float GetTotalTime() const { return (GripTime + RiseTime) * 2.f + TurnTime; }
};

//판을 트는 기계 한 단계. 부품 자리는 모두 데크(플래터와 톤암이 놓이는 면) 기준이며, 세 단계가 같은 데크 치수를 씀
//값은 record_kit.json, machine_kit.json과 같음
USTRUCT(BlueprintType)
struct FRecordMachine
{
	GENERATED_BODY()

	//이 단계가 되는 상점 항목. 첫 단계는 비움
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UShopItemDefinition> RequiredItem;

	//비우면 이 단계의 메시와 놓는 자리를 바꾸지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> BodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> PlatterMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> ArmMesh;

	//주크박스의 빛나는 관과 앞유리. 없는 기계는 비움
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> TubesMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> GlassMesh;

	//본체가 놓이는 자리 (공간 기준)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FVector Location = FVector(-55., -4.5, 0.);

	//본체 기준 데크 자리. 주크박스는 판이 앞을 보고 서며 작은 판을 씀
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FTransform Deck;

	//재킷 받침대. 비우면 바꾸지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMesh> StandMesh;

	//받침대에 세운 재킷의 자리 (받침대 기준). 앞에서부터 판을 트는 순서이며 수는 FChannelModifiers::RecordSlots와 같음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TArray<FTransform> JacketSlots = { FTransform(FQuat(0.13917, 0., 0., 0.99027), FVector(0., 1.8, 1.6)) };

	//재킷을 치우거나 세울 때 겹친 다른 재킷에서 먼저 빼는 거리. 재킷이 하나면 0
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FVector JacketPull = FVector::ZeroVector;

	//판 하나를 되풀이하는 횟수. 톤암이 이 횟수만큼 안쪽까지 갔다가 돌아옴
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "1"))
	int32 RepeatCount = 4;

	//한 면이 끝나면 판을 뒤집는 장치. 없는 기계는 판을 치웠다가 다시 올림
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FRecordFlipper Flipper;

	//치운 판이 향하는 곳 (플래터에 놓인 판 기준). 방송 화면 밖이거나 보관함 안이어야 사라지는 순간이 보이지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FTransform DiscAway = FTransform(FVector(45., 35., 30.));

	//판을 바꿀 때 축에서 빠질 때까지 먼저 똑바로 드는 높이
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "cm"))
	float DiscRise = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	FAccentLight Light;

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

//받침대의 자리 하나에 보이는 재킷
USTRUCT()
struct FShownJacket
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> Record;

	//0은 받침대 위, 1은 치운 자리
	float Alpha = 0.f;

	//손에서 이 자리로 오는 중인 재킷. 다 오면 Record가 됨. 없으면 nullptr
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> Incoming;

	//Incoming을 옮기고 있는 판
	TWeakObjectPtr<ARecordItem> Carrier;
};

//레코드판 채널 공간. 남은 재생 시간에 맞춰 판과 톤암을 움직이고 음악을 재생하며, 판 교체와 책장의 재고를 보여 줌
//판 집기·재킷 세우기·바늘 옮기기·닦기로 상태를 바꾸는 입구. 규칙은 URecordBehavior가 담당
UCLASS()
class STREAMING24_API ARecordStation : public AChannelStation
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	ARecordStation();

	virtual void Tick(float DeltaSeconds) override;

	//지금 틀고 있는 판. 멈췄거나 개설되지 않았으면 nullptr. 화면 강제 값은 반영하지 않음
	const URecordDefinition* FindPlayingRecord() const;

	virtual bool UseMaterialItem(AChannelMaterialItem& Item) override;

	//차례를 기다리거나 다 튼 판도 기계에 놓여 있음
	virtual bool IsMaterialPlaced(const UChannelMaterialDefinition& Material) const override;

	ERecordDiscStatus GetDiscStatus(const UChannelMaterialDefinition& Material) const;

	//튀는 중이면 바늘 옮기기, 아니면 올린 판 꺼내기
	virtual FText GetBareHandPrompt() const override;
	virtual float GetBareHandHoldTime() const override;
	virtual FName GetBareHandSubject() const override;
	virtual FName GetBareHandAction() const override;
	virtual void InteractBareHand(AStreamPlayerCharacter& Interactor) override;

	bool IsJacketOnStand(const UChannelMaterialDefinition& Material) const;

	//받침대에 세운 그 판의 재킷이 놓이는 자리 (월드). 세우지 않았으면 첫 자리
	FTransform GetJacketPose(const UChannelMaterialDefinition& Material) const;

	//책장에 꽂은 그 판의 재킷 자리 (월드)
	FTransform GetShelfPose(const UChannelMaterialDefinition& Material) const;

	//재킷을 세우고 판을 넣을 수 있는 자리 수
	int32 GetSlotCount() const;

	//AimedSlot을 바라보고 세울 때 재킷이 들어갈 자리
	int32 FindJacketTarget(int32 AimedSlot) const;

	//그 자리에 세워 둔 재킷. 없으면 nullptr
	const URecordDefinition* FindSlotJacket(int32 Slot) const;

	//그 자리에 넣어 둔 판. 없으면 nullptr
	const URecordDefinition* FindSlotDisc(int32 Slot) const;

	//손에 든 판의 재킷을 받침대에 세움. 빈자리가 없으면 바라보는 자리의 재킷을 치움
	void PlaceJacket(ARecordItem& Item, int32 AimedSlot);

	//받침대에 세운 재킷을 빼서 손에 든 그 판에 씌움
	void CoverRecord(const UChannelMaterialDefinition& Material);

	//책장에서 판을 더 꺼낼 수 있는지 여부. 밖에 나온 판이 기계의 자리 수만큼 있으면 불가
	bool CanTakeOutRecord() const;

	//그 자리의 판을 꺼내 손에 듦
	void TakeOffRecord(AStreamPlayerCharacter& Interactor, int32 Slot);

	//판 한 면의 먼지 (0~1)
	float GetDust(const UChannelMaterialDefinition& Material, bool bBackSide) const;

	void SetDust(const UChannelMaterialDefinition& Material, bool bBackSide, float Dust);

#if !UE_BUILD_SHIPPING
	//튀고 있으면 멈추고, 아니면 튀게 함
	void DebugToggleSkip();

	//가진 판 모두의 양면 먼지를 바꿈
	void DebugSetDust(float Dust);

	//올린 판을 뒤집어 처음부터 재생
	void DebugTurnOver();

	//틀고 있는 면이 다음 게임 1분에 끝나게 함
	void DebugEndSide();
#endif
#pragma endregion

protected:
#pragma region "Protected Variables"
	//기계 본체. 레코드를 들고 조준하면 판을 바꿈
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UMaterialRefillComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> PlatterMesh;

	//플래터, 판, 톤암의 기준면
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<USceneComponent> DeckRoot;

	//재질 칸 0은 비닐, 1은 라벨
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> DiscMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> ArmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> LiftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> RingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> GripMesh;

	//GripMesh의 맞은편 집게
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> OppositeGripMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> TubesMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> GlassMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UPointLightComponent> MachineLight;

	//처음부터 놓여 있는 화분
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Decor")
	TObjectPtr<UStaticMeshComponent> PlantMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Decor")
	TObjectPtr<UDecorSlotComponent> CandleDecor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Decor")
	TObjectPtr<UDecorSlotComponent> IncenseDecor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Decor")
	TObjectPtr<UDecorSlotComponent> CatMotherDecor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Decor")
	TObjectPtr<UDecorSlotComponent> CatKittenDecor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Decor")
	TObjectPtr<UDecorSlotComponent> SnowGlobeDecor;

	//기계에 넣은 판의 재킷을 세워 두는 받침대
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> StandMesh;

	//첫 자리의 재킷. 나머지 자리는 이것과 같은 메시로 만듦
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> JacketMesh;

	//책장에 놓는 칸막이. 칸은 채널 정의의 Materials 순서대로 왼쪽부터
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Shelf")
	TObjectPtr<UStaticMeshComponent> ShelfRackMesh;

	//조준하면 판을 고르는 화면을 여는 상자. 칸막이 전체를 덮음
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Shelf")
	TObjectPtr<URecordShelfComponent> ShelfPick;

	//재킷 받침대를 덮는 조준 상자. 자리가 여럿인 받침대는 SlotPicks를 씀
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<URecordStandComponent> StandPick;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<URecordMusicComponent> Music;

	//잠들 때 음악이 잦아드는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "s"))
	float SleepFadeTime = 1.5f;

	//업그레이드 순서대로. 산 것 중 가장 뒤의 단계를 씀
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	TArray<FRecordMachine> Machines;

	//남은 재생 시간으로 쓰는 게이지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0"))
	int32 PlayGaugeIndex = 0;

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

	//치운 재킷이 향하는 곳 (받침대 기준). 방송 화면 밖
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FVector JacketSwapOffset = FVector(0., 45., 92.);

	//칸 하나의 폭
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "0.1", Units = "cm"))
	float ShelfSlotPitch = 12.37f;

	//칸 가운데에 똑바로 꽂은 재킷의 자리 (칸막이 가운데 칸 기준)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf")
	FTransform JacketInSlot = FTransform(FRotator(0., -90., 0.), FVector(0., 0.1, 0.16));

	//한 칸에 보여 주는 재킷 수의 상한. 재고가 더 많아도 칸을 넘지 않게 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "1"))
	int32 MaxJacketsPerSlot = 20;

	//칸에 꽂은 재킷 사이의 간격
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "0", Units = "cm"))
	float ShelfJacketGap = 0.46f;

	//재킷이 왼쪽 칸막이에 기댄 각도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "0", ClampMax = "15", Units = "deg"))
	float ShelfJacketLean = 4.f;

	//칸막이 철판의 두께
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Shelf", meta = (ClampMin = "0", Units = "cm"))
	float ShelfPlateThickness = 0.14f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void OnMaterialUsed(const UChannelMaterialDefinition& Material) override;
	virtual void PutInPlace(AChannelMaterialItem& Item) override;
	virtual void OnProgressLoaded() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//지금 기계에 보이는 판. 교체 연출 동안에는 상태보다 늦게 바뀜
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> ShownRecord;

	//지금 기계에 보이는 판의 윗면. 뒤집는 연출이 끝난 뒤에 바뀜
	bool bShownBackSide = false;

	//받침대의 자리 순서. 기계를 바꿔 자리가 줄어도 만든 컴포넌트는 남겨 둠
	UPROPERTY(Transient)
	TArray<FShownJacket> ShownJackets;

	//자리가 여럿인 받침대에서 재킷 하나씩을 덮는 조준 상자
	UPROPERTY(Transient)
	TArray<TObjectPtr<URecordStandComponent>> SlotPicks;

	//채널 정의의 Materials와 같은 순서. 레코드가 아닌 항목은 nullptr
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> ShelfJackets;

	//지금 쓰는 단계. 아직 정하지 않았으면 INDEX_NONE
	int32 MachineIndex = INDEX_NONE;

	//주크박스 불빛이 흔들리는 시간
	double LightTime = 0.0;

	//칸마다 보여 주고 있는 재킷 수
	TArray<int32> ShownStocks;

	ERecordSwapPhase SwapPhase = ERecordSwapPhase::None;

	//0은 플래터 위, 1은 치운 자리
	float SwapAlpha = 0.f;

	//손에서 플래터로 오는 판. 톤암과 플래터가 멈출 때까지 치운 자리에서 기다렸다가 DiscMesh로 이어짐
	TWeakObjectPtr<ARecordItem> ArrivingDisc;

	//플래터의 판에 덧그리는 먼지. 재질은 손에 드는 판의 것을 함께 씀
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DustInstance;

	//판 전체를 덮는 먼지 마스크
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FullMask;

	//뒤집기 시작한 뒤 지난 시간. 뒤집는 중이 아니면 0
	float FlipTime = 0.f;

	//같은 장르의 새 판으로 바꿀 때도 연출을 보여 주기 위한 요청
	bool bSwapRequested = false;

	//지금 상태에서 바로 시작했는지 여부. false면 다음 갱신에서 연출 없이 맞춤
	bool bStarted = false;

	float SpinSpeed = 0.f;

	float SpinAngle = 0.f;

	//플래터를 기준으로 판이 놓인 각도. 뒤집어 내려놓은 판이 제자리에서 돌아 보이지 않게 함
	float DiscAngle = 0.f;

	float ArmYaw = 0.f;

	//0은 내린 상태, 1은 든 상태
	float ArmLift = 0.f;
#pragma endregion

#pragma region "Private Functions"
	void BuildShelf();

	//지금 단계. 단계가 없으면 기본값
	const FRecordMachine& GetMachine() const;

	//화면 강제 값과 구매 기록에 맞는 단계
	int32 FindMachineIndex() const;

	void ApplyMachine(int32 NewIndex);

	//지금 단계의 자리 수에 맞게 받침대의 재킷과 조준 상자를 마련
	void BuildStand();

	//화면 강제 값을 반영한 남은 재생 시간 (0~1)
	float GetPlayGauge() const;

	//화면 강제 값을 반영한 판
	const URecordDefinition* FindWantedRecord() const;

	//빈손으로 기계를 누르면 집히는 판의 자리. 판을 바꾸는 중에는 아직 보이는 판의 자리
	int32 FindBareHandSlot() const;

	//화면 강제 값을 반영한 그 자리의 재킷. 지금 받침대에 없는 자리면 nullptr
	const URecordDefinition* FindWantedJacket(int32 Slot) const;

	//보이는 장르를 강제하지 않으면 nullptr
	const URecordDefinition* FindForcedRecord() const;

	void ApplyRecord(const URecordDefinition* Record);

	static void ApplyJacket(FShownJacket& Jacket, const URecordDefinition* Record);

	//채널 정의에 레코드 규칙이 없으면 기본값
	const URecordBehavior& GetRecordBehavior() const;

	//되풀이까지 반영해 바늘이 있어야 할 각도
	float GetPlayYaw(float Gauge) const;

	void StartFromState();

	//같은 판의 면만 바뀌어 기계가 직접 뒤집을 차례인지 여부. 뒤집기 시작한 뒤의 진행은 SwapPhase가 정함
	bool ShouldFlip() const;

	//지금부터 톤암과 플래터가 멈추고 하던 연출도 끝나 판을 만질 수 있을 때까지의 현실 시간
	float GetStopSeconds() const;

	void UpdateSwap(float DeltaSeconds);

	void UpdateJackets(float DeltaSeconds);

	//치운 정도(0~1)에 맞는 재킷의 자리 (받침대 기준)
	FTransform GetJacketTransform(int32 Slot, float Alpha) const;

	//손에서 오는 재킷을 맞을 준비를 하고, 다 오면 그 자리에 보여 줌. 오는 중이 아니면 false 반환
	bool UpdateIncoming(int32 Slot, float DeltaSeconds);

	//플래터의 판에서 위를 보는 면의 먼지를 그림
	void UpdateDust();

	//손에서 오는 판의 놓을 자리를 맞추고, 다 오면 DiscMesh로 바꿈
	void UpdateArrivingDisc();

	void DropArrivingDisc();

	//치운 자리에 있는 판의 자리 (월드)
	FTransform GetDiscAwayPose(bool bBackSide) const;

	//치운 정도(0~1)에 맞게 판이 플래터에서 떨어진 거리 (데크 기준)
	FVector GetDiscCarry(float Alpha) const;

	void UpdateMusic();

	//축에서 빠진 판이 치운 자리로 옮겨 간 비율
	static float GetDiscMove(float Alpha);

	void UpdateMachine(float DeltaSeconds);

	void UpdateShelf();

	//왼쪽 칸막이에 기대어 꽂은 재킷의 자리 (칸 가운데 기준). Order는 왼쪽부터 0
	FTransform GetShelfJacketTransform(int32 Order) const;

	//판을 SwapAlpha에 맞는 자리에 둠
	void PlaceSwapMeshes();

	void PlaceMachineParts();

	//FlipTime에 맞게 뒤집는 장치를 둠
	void PlaceFlipper();

	//뒤집는 동안 판이 들린 높이 (0~1)
	float GetFlipRise() const;

	//판의 윗면과 뒤집기를 반영한 X축 회전. 앞면이 위면 회전 없음
	FQuat GetDiscTurn() const;

	//올려 둔 면에 따른 X축 회전
	FQuat GetSideTurn() const;

	//지금 보이는 판의 윗면이 뒷면인지 여부. 뒤집는 중이면 돈 정도로 정함
	bool IsBackSideUp() const;

	//뒤집는 동안 고리가 돈 회전
	FQuat GetFlipTurn() const;

	//도는 동안은 겉모양이 같아 그림자를 다시 그리지 않고, 판을 옮기는 동안만 다시 그림
	void SetDiscShadowMoving(bool bMoving);
#pragma endregion
};
