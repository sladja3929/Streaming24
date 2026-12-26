//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/AccentLight.h"
#include "Channel/ChannelStation.h"
#include "RecordStation.generated.h"

class ARecordItem;
class UDecorSlotComponent;
class UInstancedStaticMeshComponent;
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

//판을 바꾸는 연출의 단계
enum class ERecordSwapPhase : uint8
{
	None,
	TakeOff,
	PutOn,
	//기다리던 다음 판이 플래터로 떨어짐
	Drop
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

	//가득 찬 게이지 동안 이어서 트는 판의 수
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "1"))
	int32 DiscCount = 1;

	//판 하나를 되풀이하는 횟수. 톤암이 이 횟수만큼 안쪽까지 갔다가 돌아옴
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "1"))
	int32 RepeatCount = 4;

	//다음 판이 매달려 기다리는 자리(아래부터). 있으면 판이 플래터 위로 떨어져 쌓이고, 없으면 한 장씩 치우고 새로 올림
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record")
	TArray<FVector> WaitingDiscs;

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

	//튀는 중이면 바늘 옮기기, 아니면 올린 판 집기
	virtual FText GetBareHandPrompt() const override;
	virtual float GetBareHandHoldTime() const override;
	virtual void InteractBareHand(AStreamPlayerCharacter& Interactor) override;

	bool IsJacketOnStand(const UChannelMaterialDefinition& Material) const;

	//손에 든 판의 재킷을 받침대에 세움. 세워 둔 재킷은 치움
	void PlaceJacket(ARecordItem& Item);

	//재킷만 세우고 올리지 않은 판을 책장에 꽂으면 틀고 있는 판의 재킷을 다시 세움
	void RestoreJacket(const UChannelMaterialDefinition& Shelved);

	//판 한 면의 먼지 (0~1)
	float GetDust(const UChannelMaterialDefinition& Material, bool bBackSide) const;

	void SetDust(const UChannelMaterialDefinition& Material, bool bBackSide, float Dust);

	//이보다 먼지가 적으면 자는 동안에도 튀지 않는 깨끗한 면
	float GetCleanDust() const;

#if !UE_BUILD_SHIPPING
	//튀고 있으면 멈추고, 아니면 튀게 함
	void DebugToggleSkip();

	//가진 판 모두의 양면 먼지를 바꿈
	void DebugSetDust(float Dust);

	//올린 판을 뒤집어 처음부터 재생
	void DebugTurnOver();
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

	//틀고 있는 판의 재킷을 세워 두는 받침대
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> StandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<UStaticMeshComponent> JacketMesh;

	//책장에 놓는 칸막이. 칸은 채널 정의의 Materials 순서대로 왼쪽부터
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Shelf")
	TObjectPtr<UStaticMeshComponent> ShelfRackMesh;

	//조준하면 판을 고르는 화면을 여는 상자. 칸막이 전체를 덮음
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record|Shelf")
	TObjectPtr<URecordShelfComponent> ShelfPick;

	//재킷 받침대를 덮는 조준 상자
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<URecordStandComponent> StandPick;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Record")
	TObjectPtr<URecordMusicComponent> Music;

	//튈 때 바늘을 옮기느라 누르고 있어야 하는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "s"))
	float FixSkipHoldTime = 1.f;

	//올린 판을 집을 때 누르고 있어야 하는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "s"))
	float TakeOffHoldTime = 0.6f;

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

	//매달린 판이 플래터까지 떨어지는 데 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look", meta = (ClampMin = "0.05", Units = "s"))
	float DropTime = 0.3f;

	//치운 재킷이 향하는 곳 (받침대 기준). 방송 화면 밖
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record|Look")
	FVector JacketSwapOffset = FVector(0., 45., 92.);

	//받침대에 세운 재킷의 자리 (받침대 기준)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Record")
	FTransform JacketOnStand = FTransform(FQuat(0.13917, 0., 0., 0.99027), FVector(0., 1.8, 1.6));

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
	virtual void OnProgressLoaded() override;
#pragma endregion

private:
#pragma region "Private Variables"
	//지금 기계에 보이는 판. 교체 연출 동안에는 상태보다 늦게 바뀜
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> ShownRecord;

	bool bShownBackSide = false;

	//지금 받침대에 보이는 재킷
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> ShownJacket;

	//0은 받침대 위, 1은 치운 자리
	float JacketAlpha = 0.f;

	//채널 정의의 Materials와 같은 순서. 레코드가 아닌 항목은 nullptr
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> ShelfJackets;

	//지금 틀고 있지 않은 판(플래터에 쌓였거나 매달린 판). 이어 트는 순서에서 DiscMesh의 판만 뺀 것
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> StackDiscs;

	//지금 쓰는 단계. 아직 정하지 않았으면 INDEX_NONE
	int32 MachineIndex = INDEX_NONE;

	//지금 플래터에 올라 있는 판이 이어 트는 순서에서 몇 번째인지
	int32 DiscIndex = 0;

	//주크박스 불빛이 흔들리는 시간
	double LightTime = 0.0;

	//칸마다 보여 주고 있는 재킷 수
	TArray<int32> ShownStocks;

	ERecordSwapPhase SwapPhase = ERecordSwapPhase::None;

	//0은 플래터 위, 1은 치운 자리(떨어지는 중이면 매달린 자리)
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

	//지금 단계. 단계가 없으면 기본값
	const FRecordMachine& GetMachine() const;

	//화면 강제 값과 구매 기록에 맞는 단계
	int32 FindMachineIndex() const;

	void ApplyMachine(int32 NewIndex);

	//화면 강제 값을 반영한 남은 재생 시간 (0~1)
	float GetPlayGauge() const;

	//화면 강제 값을 반영한 판
	const URecordDefinition* FindWantedRecord() const;

	//화면 강제 값을 반영한 받침대의 재킷
	const URecordDefinition* FindWantedJacket() const;

	//보이는 장르를 강제하지 않으면 nullptr
	const URecordDefinition* FindForcedRecord() const;

	void ApplyRecord(const URecordDefinition* Record);

	void ApplyJacket(const URecordDefinition* Record);

	//채널 정의에 레코드 규칙이 없으면 기본값
	const URecordBehavior& GetRecordBehavior() const;

	void TakeOffRecord(AStreamPlayerCharacter& Interactor);

	//남은 재생 시간에 맞는 판의 순서
	int32 GetWantedDiscIndex(float Gauge) const;

	//되풀이까지 반영해 바늘이 있어야 할 각도
	float GetPlayYaw(float Gauge) const;

	void StartFromState();

	void UpdateSwap(float DeltaSeconds);

	void UpdateJacket(float DeltaSeconds);

	//받침대의 재킷이 바뀌면 꺼내 둔 판의 재킷 유무도 바뀜
	void RefreshItems();

	void UpdateMusic();

	//축에서 빠진 판이 치운 자리로 옮겨 간 비율
	float GetDiscMove() const;

	void UpdateMachine(float DeltaSeconds);

	void UpdateShelf();

	//왼쪽 칸막이에 기대어 꽂은 재킷의 자리 (칸 가운데 기준). Order는 왼쪽부터 0
	FTransform GetShelfJacketTransform(int32 Order) const;

	//판을 SwapAlpha에 맞는 자리에 둠
	void PlaceSwapMeshes();

	void PlaceMachineParts();

	//도는 동안은 겉모양이 같아 그림자를 다시 그리지 않고, 판을 옮기는 동안만 다시 그림
	void SetDiscShadowMoving(bool bMoving);
#pragma endregion
};
