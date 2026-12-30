//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelDefinition.h"
#include "CampfireStation.generated.h"

class AChannelMaterialItem;
class UAudioComponent;
class UCampfireBehavior;
class UChoppingBlockComponent;
class UFireStarterComponent;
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

//손에서 불로 옮기는 중인 장작 하나. 게이지에는 이미 들어갔고, 화면에는 자리에 놓인 뒤 반영
struct FCampfireLogOnWay
{
	TWeakObjectPtr<AChannelMaterialItem> Item;

	TWeakObjectPtr<const UChannelMaterialDefinition> Material;

	//놓일 LogSlots 자리. 자리가 없으면 INDEX_NONE
	int32 SlotIndex = INDEX_NONE;

	//자리에 놓일 모습 (FireRoot 기준)
	FTransform Pose;

	//이 장작을 넣기 전과 넣은 뒤의 게이지
	float OldFuel = 0.f;

	float NewFuel = 0.f;

	//나중에 넣은 장작이 먼저 놓였는지 여부
	bool bNewerPlaced = false;
};

//모닥불 채널. 연료 게이지에서 장작의 모습을, 연료와 불 상태(FCampfireState)에서 숯불·불·연기·불빛을 계산
//보충하면 게이지가 올라 탄 장작이 새 장작으로 돌아오고, 불은 빈손으로 화로를 길게 눌러 따로 붙이고 끔. 붙이는 동안의 토치는 UFireStarterComponent가 보여 줌
//화로 단계는 상점 구매 기록으로 정함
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

	virtual FText GetBareHandPrompt() const override;
	virtual FText GetBareHandBlockReason() const override;
	virtual float GetBareHandHoldTime() const override;
	virtual FName GetBareHandSubject() const override;
	virtual void InteractBareHand(AStreamPlayerCharacter& Interactor) override;

	//지금 시간대의 불빛 배율
	float GetLightPhaseScale() const;

	//절단목을 패면 나올 쪼갬목을 모두 보관할 수 있는지 여부
	bool HasRoomForPieces(const UFirewoodBlockDefinition& Block) const;

	//다 팬 절단목 1개를 쪼갬목 재고로 바꿈. 절단목이 없으면 false 반환
	bool FinishBlock(const UFirewoodBlockDefinition& Block);

	//불이 꺼졌는데 땔 것도, PackPrice짜리 묶음을 살 돈도 없어 더 진행할 수 없는 상태인지 여부
	static bool NeedsFreePack(const UChannelDefinition& Channel, const FChannelState& State, int32 FuelGauge, double Money, double PackPrice);

	//게이지가 OldFuel에서 NewFuel로 오를 때 새 장작을 놓을 자리. 다 타서 빈 자리를 먼저 고르고, 없으면 가장 많이 되살아나는 자리
	//Busy에 있는 자리는 제외하며, 남은 자리가 없으면 INDEX_NONE
	static int32 FindLogSlot(TConstArrayView<FCampfireLogSlot> Slots, float OldFuel, float NewFuel, TConstArrayView<int32> Busy);

	//PlacedSlot에 놓인 장작의 수종을 입힐 자리. 놓인 자리와, 다 타서 비었다가 함께 다시 보이는 자리
	//Kept에 있는 자리는 다른 장작의 것이므로 제외
	static TArray<int32> FindSpeciesSlots(TConstArrayView<FCampfireLogSlot> Slots, float OldFuel, float NewFuel, int32 PlacedSlot, TConstArrayView<int32> Kept);

#if !UE_BUILD_SHIPPING
	//비가 내려도 붙임. 연료가 없으면 붙지 않음
	void DebugToggleFire();

	//타고 있는 불이 비에 젖은 정도 (0~1)
	void DebugSetDampness(float Dampness);
#endif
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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UFireStarterComponent> FireStarter;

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

	//막 붙은 불의 세기 (제 세기로 타는 불이 1). 이보다 작으면 불꽃이 거의 보이지 않아 붙였는지 알기 어려움
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float IgniteFlame = 0.45f;

	//불을 붙인 뒤 제 세기로 타오르기까지 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", Units = "s"))
	float IgniteTime = 4.f;

	//불을 끈 뒤 불꽃이 사라지기까지 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", Units = "s"))
	float PutOutTime = 1.5f;

	//비에 다 젖어 꺼지기 직전의 불 세기 (마른 불일 때 1)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float DampFlame = 0.3f;

	//직접 끄거나 비에 꺼진 뒤 숯불이 다 식기까지 걸리는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "1", Units = "s"))
	float DouseCoolTime = 15.f;

	//직접 끄거나 비에 꺼진 직후 김과 연기가 피어오르는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", Units = "s"))
	float DouseSmokeTime = 10.f;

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

	//새로 놓은 장작이 불에 닿아 둘레의 타는 정도까지 타 들어가는 시간. 꺼진 불에서는 타지 않음
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", Units = "s"))
	float LogCatchTime = 10.f;

	//보충 직후 불똥과 연기가 잠깐 늘어나는 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Campfire|Look", meta = (ClampMin = "0.1", Units = "s"))
	float RefillBurstTime = 6.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void BeginPlay() override;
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

	//자리마다 장작이 놓인 모습 (FireRoot 기준). 새로 놓을 때 든 방향에 가깝게 앞뒤가 바뀔 수 있음
	TArray<FTransform> LogPoses;

	//자리마다 새로 놓은 뒤 불이 붙어 있는 동안 1에서 0으로 줄어드는 값. 클수록 덜 탄 모습
	TArray<float> FreshLogs;

	TArray<FCampfireLogOnWay> LogsOnWay;

	//자리마다 마지막으로 반영한 타는 정도. 변화가 있을 때만 트랜스폼 갱신
	TArray<float> ShownBurns;

	int32 StageIndex = INDEX_NONE;

	float BaseCameraHeight = 0.f;

	float BaseLightRadius = 0.f;

	//화면에 보이는 연료량. 음수면 아직 한 번도 반영하지 않은 상태
	float ShownFuel = -1.f;

	//직전 프레임의 실제 게이지. 보충으로 새 장작이 된 자리를 가리는 기준. 음수면 아직 읽지 않은 상태
	float LastGauge = -1.f;

	//화면에 보이는 불의 기세 (0은 꺼진 불, 1은 마른 채로 타는 불). 연료량에 따른 크기는 따로 곱함
	float ShownFire = 0.f;

	//직전 프레임에 불이 꺼져 있었는지 여부
	bool bWasOut = false;

	//연료가 남은 채 꺼졌는지 여부. 이때는 숯불이 빨리 식음
	bool bDoused = false;

	//연료가 남은 채 꺼진 직후 1에서 0으로 줄어드는 값
	float DouseSmoke = 0.f;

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

	static float GetBurn(const FCampfireLogSlot& Slot, float Fuel);

	//장작 재질에 불이 붙는 점과 거리 범위 전달. 놓인 모습이 바뀔 때마다 다시 정함
	void SetBurnOriginData(UStaticMeshComponent* Log, const FTransform& Pose) const;

	//그 자리에 놓일 모습(FireRoot 기준). 앞뒤 중 장작의 길이 방향이 든 방향에 가까운 쪽
	FTransform GetPlacedPose(const AChannelMaterialItem& Item, int32 SlotIndex) const;

	//든 물체가 갈 자리(월드). 놓인 뒤 이어서 보일 장작과 크기·위치가 같아지는 배율 포함
	FTransform GetPutDownTarget(const AChannelMaterialItem& Item, const FCampfireLogOnWay& Log) const;

	//옮기던 장작이 자리에 닿음. 이어서 그 자리의 장작이 보임
	void LandLog(TWeakObjectPtr<AChannelMaterialItem> Item);

	//옮기는 중인 장작의 자리. bWithFresh면 갓 놓은 장작의 자리도 포함
	TArray<int32> FindTakenSlots(bool bWithFresh) const;

	//LogsOnWay의 장작 하나를 화면에 반영하고 목록에서 제거
	void ApplyLog(int32 Index);

	//숯불과 장작에 보일 열기 (0~1). 불을 붙이는 동안에는 옮겨붙는 불에 달아오름
	float GetShownHeat() const;

	//bForce면 변화가 없어도 모든 자리를 다시 반영
	void UpdateLogs(bool bForce);

	//Flame은 0~1의 불 세기
	//Flame은 타고 있는 불, CatchFlame은 불을 붙이는 동안 옮겨붙는 불꽃. 소리는 타고 있는 불에서만 남
	void UpdateEffects(float Flame, float CatchFlame);

	//더 진행할 수 없는 상태면 FreePack 지급
	void GiveFreePack(const FChannelState& State);

	void ShowMessage(const FText& Text) const;

	const UCampfireBehavior& GetCampfireBehavior() const;

	//연료가 남은 채 불이 꺼진 순간의 연출 시작
	void StartDouse();

	//bOut이 바뀐 순간을 찾아 연출과 안내에 반영
	void UpdateOut(bool bOut, bool bFirst);

	//채널이 닫혀 있을 때 불·소리 정지
	void StopEffects();
#pragma endregion
};
