//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelDefinition.h"
#include "CampfireStation.generated.h"

class UAudioComponent;
class UChoppingBlockComponent;
class UFirewoodBlockDefinition;
class UGameClockSubsystem;
class UMaterialInterface;
class UNiagaraComponent;
class UPointLightComponent;
class UMaterialShopItem;
class UShopItemDefinition;
class UStaticMesh;
class UStaticMeshComponent;

//화로 한 단계. 배열 뒤쪽일수록 높은 단계이며, 조건을 채운 가장 높은 단계를 씀
USTRUCT(BlueprintType)
struct FCampfirePitStage
{
	GENERATED_BODY()

	//이 단계를 여는 상점 항목. 비우면 처음부터 쓰는 단계
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<const UShopItemDefinition> RequiredItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UStaticMesh> PitMesh;

	//불이 놓이는 화로 바닥의 높이
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (Units = "cm"))
	float FireHeight = 3.f;

	//불·숯불·장작의 크기 배율. 큰 화로일수록 굵고 긴 장작을 땜
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0.1"))
	float FireScale = 1.f;

	//화로가 높아진 만큼 방송 카메라를 올리는 높이
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (Units = "cm"))
	float CameraRaise = 0.f;
};

//불 속에 고정된 장작 자리 하나. 연료가 줄면 자리마다 정해진 구간에서 타 들어감
USTRUCT(BlueprintType)
struct FCampfireLogSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UStaticMesh> Mesh;

	//불 중심 기준 자리. 크기는 쓰지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire")
	FTransform Transform;

	//연료가 이 비율 아래로 내려가면 타기 시작
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0", ClampMax = "1.5"))
	float BurnStart = 1.f;

	//연료가 이 비율이면 다 타서 사라짐. 0보다 작으면 불이 꺼져도 숯으로 남음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "-1", ClampMax = "1"))
	float BurnEnd = 0.5f;
};

//모닥불 채널. 연료 게이지 하나에서 장작·숯불·불·연기·불빛을 모두 계산하므로 저장할 상태가 따로 없음
//보충하면 게이지가 올라 탄 장작이 새 장작으로 돌아옴. 화로 단계는 상점 구매 기록으로 정함
UCLASS()
class STREAMING24_API ACampfireStation : public AChannelStation
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	ACampfireStation();

	virtual void Tick(float DeltaSeconds) override;

	//그루터기에 올려 둔 절단목도 놓인 것으로 봄
	virtual bool IsMaterialPlaced(const UChannelMaterialDefinition& Material) const override;

	//보관함으로 날아가는 중인 쪼갬목은 빼고 셈
	virtual int32 GetDisplayedStock(const UChannelMaterialDefinition& Material) const override;

	//절단목을 패면 나올 쪼갬목을 모두 보관할 수 있는지 여부
	bool HasRoomForPieces(const UFirewoodBlockDefinition& Block) const;

	//다 팬 절단목 1개를 쪼갬목 재고로 바꿈. 절단목이 없으면 false 반환
	bool FinishBlock(const UFirewoodBlockDefinition& Block);

	//불이 꺼졌는데 땔 것도, PackPrice짜리 묶음을 살 돈도 없어 더 진행할 수 없는 상태인지 여부
	static bool NeedsFreePack(const UChannelDefinition& Channel, const FChannelState& State, int32 FuelGauge, double Money, double PackPrice);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UStaticMeshComponent> PitMesh;

	//화로 단계에 따라 높이와 크기가 바뀌는 불의 기준점
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<USceneComponent> FireRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UStaticMeshComponent> EmberBed;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UNiagaraComponent> FlameEffect;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UNiagaraComponent> SmokeEffect;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UNiagaraComponent> SparkEffect;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UPointLightComponent> FireLight;

	//타는 소리 루프. 소리 에셋을 지정하면 불 세기에 맞춰 재생
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UAudioComponent> FireLoopAudio;

	//탁탁 튀는 소리 루프. 장작 수종의 불똥 배율을 따름
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UAudioComponent> CrackleAudio;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire|Chop")
	TObjectPtr<UStaticMeshComponent> StumpMesh;

	//그루터기 윗면 가운데에 두는 조준 영역
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire|Chop")
	TObjectPtr<UChoppingBlockComponent> ChoppingBlock;

	//돈도 땔 것도 없이 불이 꺼지면 거저 주는 묶음. 비우면 주지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Chop")
	TObjectPtr<UMaterialShopItem> FreePack;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire")
	TArray<FCampfirePitStage> PitStages;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire")
	TArray<FCampfireLogSlot> LogSlots;

	//불의 연료로 쓰는 게이지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0"))
	int32 FuelGaugeIndex = 0;

	//보이는 연료량이 실제 게이지를 따라가는 속도. 보충과 시간 건너뛰기가 튀어 보이지 않게 함
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1"))
	float FuelFollowSpeed = 1.2f;

	//연료가 거의 없을 때의 불 세기 (가득일 때 1)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float MinFlame = 0.3f;

	//연료가 바닥나 불이 꺼진 뒤 숯불이 다 식기까지 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "1", Units = "s"))
	float EmberCoolTime = 90.f;

	//다 탄 장작의 굵기 비율
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", ClampMax = "1"))
	float BurntThickness = 0.5f;

	//다 탄 장작의 길이 비율
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", ClampMax = "1"))
	float BurntLength = 0.8f;

	//타면서 숯불 쪽으로 내려앉는 깊이 (불 크기 1 기준)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0", Units = "cm"))
	float BurntSink = 5.f;

	//장작에 불이 붙기 시작하는 점 (FireRoot 기준). 장작 재질이 이 점에서 가까운 쪽부터 숯, 재 순서로 바꿈
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look")
	FVector BurnOrigin = FVector(0., 0., 5.);

	//불 세기 1일 때의 불빛 세기. 불빛은 거리 제곱 감쇠를 쓰지 않아 단위가 없음
	//밤에 화로 둘레 땅과 풀이 불빛으로 밝아지는 값이며, 다른 시간대는 LightPhaseScale로 줄임
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Light", meta = (ClampMin = "0"))
	float LightIntensity = 6.f;

	//시간대별 불빛 배율. 낮 햇빛이 실제보다 훨씬 약하게(수 lux) 잡혀 있어, 밤 세기 그대로면 낮에 화로 돌이 하얗게 뜸
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Light")
	FDayPhaseMultipliers LightPhaseScale = { 0.5f, 0.13f, 0.5f, 1.f };

	//숯불만 남았을 때의 불빛 비율
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Light", meta = (ClampMin = "0", ClampMax = "1"))
	float EmberLightRatio = 0.06f;

	//불빛이 흔들리는 폭 (세기 대비)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Light", meta = (ClampMin = "0", ClampMax = "1"))
	float FlickerAmount = 0.22f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Light", meta = (ClampMin = "0"))
	float FlickerSpeed = 5.f;

	//보충 직후 불똥과 연기가 잠깐 늘어나는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", Units = "s"))
	float RefillBurstTime = 6.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
	virtual void OnMaterialUsed(const UChannelMaterialDefinition& Material) override;
	virtual void PutInPlace(AChannelMaterialItem& Item) override;
	virtual void OnProgressLoaded() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> GameClock;

	//LogSlots와 같은 순서
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LogMeshes;

	//자리마다 마지막으로 반영한 타는 정도. 변화가 있을 때만 트랜스폼 갱신
	TArray<float> ShownBurns;

	int32 StageIndex = INDEX_NONE;

	float BaseCameraHeight = 0.f;

	float BaseLightRadius = 0.f;

	//화면에 보이는 연료량. 음수면 아직 한 번도 반영하지 않은 상태
	float ShownFuel = -1.f;

	//직전 프레임의 실제 게이지. 보충으로 새 장작이 된 자리를 가리는 기준. 음수면 아직 읽지 않은 상태
	float LastGauge = -1.f;

	float EmberHeat = 0.f;

	float ShownEmberHeat = -1.f;

	//보충 직후 1에서 0으로 줄어드는 값
	float RefillBurst = 0.f;

	//마지막으로 넣은 장작의 배율. 저장하지 않으며 레벨을 다시 시작하거나 저장을 불러오면 기본값
	float SmokeScale = 1.f;

	float SparkScale = 1.f;

	//이펙트를 켜 둔 상태. 꺼지는 중인 컴포넌트의 활성 표시와 어긋나므로 따로 기억
	bool bFlameOn = false;

	bool bSmokeOn = false;

	bool bSparkOn = false;
#pragma endregion

#pragma region "Private Functions"
	//조건을 채운 가장 높은 화로 단계. 단계가 없으면 INDEX_NONE
	int32 FindStageIndex() const;

	void ApplyStage(int32 NewIndex);

	float GetBurn(const FCampfireLogSlot& Slot, float Fuel) const;

	//장작 재질에 불이 붙는 점과 거리 범위 전달. 자리마다 한 번만 정함
	void SetBurnOriginData(UStaticMeshComponent* Log, const FCampfireLogSlot& Slot) const;

	//bForce면 변화가 없어도 모든 자리를 다시 반영
	void UpdateLogs(bool bForce);

	//Flame은 0~1의 불 세기
	void UpdateEffects(float Flame);

	//더 진행할 수 없는 상태면 FreePack 지급
	void GiveFreePack(const FChannelState& State);

	void ShowMessage(const FText& Text) const;

	//채널이 닫혀 있을 때 불·소리 정지
	void StopEffects();
#pragma endregion
};
