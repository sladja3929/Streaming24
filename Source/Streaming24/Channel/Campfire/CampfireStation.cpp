//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Campfire/CampfireStation.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/Campfire/CampfireBehavior.h"
#include "Channel/Campfire/ChoppingBlockComponent.h"
#include "Channel/Campfire/FireStarterComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/FirewoodBlockDefinition.h"
#include "Data/FirewoodDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interaction/StreamAction.h"
#include "Materials/MaterialInterface.h"
#include "Mission/MissionSubsystem.h"
#include "NiagaraComponent.h"
#include "Progress/ChannelState.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"
#include "Sleep/SleepSubsystem.h"
#include "UI/StreamInteractionHUD.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogCampfireStation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogCampfireStation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

static TAutoConsoleVariable<float> CVarCampfireFuelOverride(TEXT("Stream.Campfire.FuelOverride"), -1.f, TEXT("모닥불이 보여 주는 연료량 강제 (0~1, -1이면 실제 게이지). 화면만 바뀌고 게이지는 그대로"), ECVF_Cheat);
static TAutoConsoleVariable<int32> CVarCampfireStageOverride(TEXT("Stream.Campfire.StageOverride"), 0, TEXT("화로 단계 강제 (1부터, 0이면 구매 기록대로)"), ECVF_Cheat);
static TAutoConsoleVariable<float> CVarCampfireEffectDensity(TEXT("Stream.Campfire.EffectDensity"), 1.f, TEXT("모닥불 불·연기·불똥 입자 수 비율 (0~1)"), ECVF_Scalability);
static TAutoConsoleVariable<int32> CVarCampfireLightShadows(TEXT("Stream.Campfire.LightShadows"), 1, TEXT("모닥불 불빛이 그림자를 드리울지 여부 (0 끔, 1 켬)"), ECVF_Scalability);

namespace
{
	//나이아가라 시스템의 사용자 파라미터. 세 이펙트가 같은 이름을 씀
	//Amount는 0~MaxEffectAmount (1이 불이 한창일 때의 양), Density는 그래픽 단계의 입자 수 비율 0~1
	const FName EffectAmountName = TEXT("Amount");
	const FName EffectDensityName = TEXT("Density");

	//장작·숯불 재질이 읽는 Custom Primitive Data 칸
	constexpr int32 BurnDataIndex = 0;
	constexpr int32 LogHeatDataIndex = 1;
	//불이 붙는 점(장작 로컬 좌표 xyz)과 그 점에서 장작까지의 가장 가까운 거리(w). 2~5번 칸
	constexpr int32 BurnOriginDataIndex = 2;
	//1 / (가장 먼 거리 - 가장 가까운 거리)
	constexpr int32 BurnReachDataIndex = 6;
	constexpr int32 EmberHeatDataIndex = 0;

	//이 값 아래의 변화는 화면에서 구분되지 않아 반영하지 않음
	constexpr float BurnStep = 0.002f;
	constexpr float HeatStep = 0.004f;

	//이 양 아래면 이펙트와 소리를 끔
	constexpr float EffectCutoff = 0.01f;

	//수종 배율과 보충 직후 증가분을 더한 이펙트 양의 상한
	constexpr float MaxEffectAmount = 2.f;

	//연료가 바닥났을 때의 숯불 열기 (가득일 때 1)
	constexpr float LowFuelHeat = 0.6f;

	void DriveEffect(UNiagaraComponent& Effect, bool& bOn, float Amount, float Density)
	{
		const bool bWanted = Amount > EffectCutoff && Effect.GetAsset();

		if (bWanted)
		{
			Effect.SetVariableFloat(EffectAmountName, Amount);
			Effect.SetVariableFloat(EffectDensityName, Density);
		}

		if (bWanted == bOn)
		{
			return;
		}

		bOn = bWanted;

		if (bWanted)
		{
			//초기화하지 않으면 엔진이 새 범위를 몇 초 뒤에야 넘겨, 그동안 장작에 가린 것으로 처리되어 그려지지 않음.
			//사그라드는 입자가 남아 있으면 이어 감
			Effect.Activate(Effect.IsComplete());
		}
		else
		{
			//이미 나온 입자는 수명대로 사라지게 둠
			Effect.Deactivate();
		}
	}

	void DriveAudio(UAudioComponent& Audio, float Volume)
	{
		if (!Audio.Sound)
		{
			return;
		}

		if (Volume > EffectCutoff)
		{
			Audio.SetVolumeMultiplier(Volume);

			if (!Audio.IsPlaying())
			{
				Audio.Play();
			}
		}
		else if (Audio.IsPlaying())
		{
			Audio.Stop();
		}
	}
}

ACampfireStation::ACampfireStation()
{
	//불빛 흔들림과 장작 변화를 매 프레임 반영
	PrimaryActorTick.bCanEverTick = true;

	PitMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PitMesh"));
	PitMesh->SetupAttachment(SceneRoot);
	PitMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	//화로 테두리가 보충 지점을 가리지 않도록 상호작용 조준은 통과
	PitMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	PitMesh->CanCharacterStepUpOn = ECB_No;

	FireRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FireRoot"));
	FireRoot->SetupAttachment(SceneRoot);

	EmberBed = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EmberBed"));
	EmberBed->SetupAttachment(FireRoot);
	EmberBed->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	FlameEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FlameEffect"));
	FlameEffect->SetupAttachment(FireRoot);
	FlameEffect->bAutoActivate = false;

	SmokeEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SmokeEffect"));
	SmokeEffect->SetupAttachment(FireRoot);
	SmokeEffect->bAutoActivate = false;

	SparkEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SparkEffect"));
	SparkEffect->SetupAttachment(FireRoot);
	SparkEffect->bAutoActivate = false;

	//위치를 흔들면 그림자 캐시가 매 프레임 무효가 되므로 세기만 흔듦
	FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
	FireLight->SetupAttachment(FireRoot);
	FireLight->SetRelativeLocation(FVector(0.f, 0.f, 55.f));

	//거리 제곱 감쇠는 화로 안(0.5 m)과 주변 땅(3 m)의 밝기 차가 수십 배라 화로가 하얗게 날아감. 완만한 감쇠 사용
	FireLight->bUseInverseSquaredFalloff = false;
	FireLight->LightFalloffExponent = 2.2f;
	FireLight->Intensity = 0.f;
	//약 2000K. 더 붉으면 흙바닥이 빨갛게 보임
	FireLight->LightColor = FColor(255, 165, 80);
	FireLight->AttenuationRadius = 900.f;
	FireLight->SourceRadius = 10.f;
	FireLight->SoftSourceRadius = 18.f;

	FireLoopAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("FireLoopAudio"));
	FireLoopAudio->SetupAttachment(FireRoot);
	FireLoopAudio->bAutoActivate = false;

	CrackleAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("CrackleAudio"));
	CrackleAudio->SetupAttachment(FireRoot);
	CrackleAudio->bAutoActivate = false;

	FireStarter = CreateDefaultSubobject<UFireStarterComponent>(TEXT("FireStarter"));
	FireStarter->SetupAttachment(FireRoot);
	FireStarter->SetRelativeLocation(FVector(0., 0., 4.));

	StumpMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StumpMesh"));
	StumpMesh->SetupAttachment(SceneRoot);
	StumpMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	//그루터기 조준은 ChoppingBlock이 받음
	StumpMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	StumpMesh->CanCharacterStepUpOn = ECB_No;

	ChoppingBlock = CreateDefaultSubobject<UChoppingBlockComponent>(TEXT("ChoppingBlock"));
	ChoppingBlock->SetupAttachment(StumpMesh);
	ChoppingBlock->SetRelativeLocation(FVector(0., 0., 38.));
}

void ACampfireStation::BeginPlay()
{
	Super::BeginPlay();

	GameClock = GetWorld()->GetSubsystem<UGameClockSubsystem>();

	if (UMissionSubsystem* Missions = GetWorld()->GetSubsystem<UMissionSubsystem>())
	{
		Missions->OnTutorialFinished.AddUObject(this, &ACampfireStation::HandleTutorialFinished);
	}

	if (USleepSubsystem* Sleep = GetWorld()->GetSubsystem<USleepSubsystem>())
	{
		Sleep->OnSleepEnded.AddUObject(this, &ACampfireStation::HandleSleepEnded);
	}

	BaseCameraHeight = BroadcastCamera->GetRelativeLocation().Z;
	BaseLightRadius = FireLight->AttenuationRadius;
	LogMeshes.Reserve(LogSlots.Num());

	for (const FCampfireLogSlot& Slot : LogSlots)
	{
		UStaticMeshComponent* Log = NewObject<UStaticMeshComponent>(this);
		Log->SetStaticMesh(Slot.Mesh);
		Log->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Log->SetupAttachment(FireRoot);
		Log->SetRelativeTransform(Slot.Transform);
		SetBurnOriginData(Log, Slot.Transform);
		Log->RegisterComponent();
		LogMeshes.Add(Log);
		LogPoses.Emplace(Slot.Transform.GetRotation(), Slot.Transform.GetLocation());
	}

	FreshLogs.Init(0.f, LogSlots.Num());

	ShownBurns.Init(-1.f, LogSlots.Num());

	//조건 없는 첫 단계가 없으면 구매 전에는 화로가 정해지지 않음
	if (!PitStages.IsValidIndex(0) || PitStages[0].RequiredItem)
	{
		DEBUG_LOG(TEXT("%s: PitStages의 첫 단계는 RequiredItem을 비운 기본 단계여야 함"), *GetName());
	}
}

void ACampfireStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FChannelState* State = GetChannelState();

	if (!State)
	{
		StopEffects();
		return;
	}

	FireStarter->Advance(DeltaSeconds, UCampfireBehavior::IsOut(*State) && GetCampfireBehavior().GetIgniteBlock(MakeContext(), *State) == EIgniteBlock::None);

	const int32 NewStage = FindStageIndex();
	bool bForce = ShownFuel < 0.f;

	if (NewStage != StageIndex)
	{
		ApplyStage(NewStage);
		bForce = true;
	}

	const float FuelOverride = CVarCampfireFuelOverride.GetValueOnGameThread();
	const float Gauge = State->Gauges.IsValidIndex(FuelGaugeIndex) ? State->Gauges[FuelGaugeIndex] : 0.f;
	float Fuel = FMath::Clamp(FuelOverride >= 0.f ? FuelOverride : Gauge, 0.f, 1.f);
	LastGauge = Gauge;

	//닿기 전에 제거된 장작은 바로 반영
	for (int32 Index = LogsOnWay.Num() - 1; Index >= 0; --Index)
	{
		if (!LogsOnWay[Index].Item.IsValid())
		{
			ApplyLog(Index);
		}
	}

	//옮기는 중인 장작은 놓일 때까지 불에 반영하지 않음
	if (FuelOverride < 0.f)
	{
		for (const FCampfireLogOnWay& Log : LogsOnWay)
		{
			Fuel = FMath::Min(Fuel, Log.OldFuel);
		}
	}

	//처음에는 지금 상태에서 바로 시작하고, 그 뒤로는 따라가며 바뀜
	const bool bFirst = ShownFuel < 0.f;
	ShownFuel = bFirst ? Fuel : FMath::FInterpTo(ShownFuel, Fuel, DeltaSeconds, FuelFollowSpeed);

	UpdateOut(UCampfireBehavior::IsOut(*State), bFirst);

	//연료 모습을 강제하면 꺼진 불도 타는 모습으로 보여 줌
	const bool bOut = bWasOut && FuelOverride < 0.f;
	const float FireTarget = bOut ? 0.f : FMath::Lerp(1.f, DampFlame, State->Campfire.Dampness);
	ShownFire = bFirst ? FireTarget : FMath::FInterpConstantTo(ShownFire, FireTarget, DeltaSeconds, FireTarget > ShownFire ? (1.f - IgniteFlame) / IgniteTime : 1.f / PutOutTime);

	if (!bOut)
	{
		for (float& Fresh : FreshLogs)
		{
			Fresh = FMath::Max(Fresh - DeltaSeconds / LogCatchTime, 0.f);
		}
	}

	//연료가 바닥나기 직전에 불이 잦아듦
	const float Lit = ShownFire * FMath::SmoothStep(0.f, 0.03f, ShownFuel);
	const float FuelScale = FMath::Lerp(MinFlame, 1.f, FMath::Pow(ShownFuel, 0.7f));
	const float Flame = Lit * FuelScale;
	const float HeatTarget = Lit * FMath::Lerp(LowFuelHeat, 1.f, ShownFuel);

	if (bFirst)
	{
		EmberHeat = HeatTarget;
	}
	else if (HeatTarget > EmberHeat)
	{
		EmberHeat = FMath::FInterpTo(EmberHeat, HeatTarget, DeltaSeconds, 1.5f);
	}
	else
	{
		//숯불은 불이 꺼진 뒤에도 천천히 식음. 연료가 바닥나 꺼질 때의 열기에서 0까지 EmberCoolTime, 가득한 불을 끌 때의 열기에서 0까지 DouseCoolTime
		const float CoolSpeed = bDoused ? 1.f / DouseCoolTime : LowFuelHeat / EmberCoolTime;
		EmberHeat = FMath::FInterpConstantTo(EmberHeat, HeatTarget, DeltaSeconds, CoolSpeed);
	}

	RefillBurst = FMath::Max(RefillBurst - DeltaSeconds / RefillBurstTime, 0.f);
	DouseSmoke = FMath::Max(DouseSmoke - DeltaSeconds / DouseSmokeTime, 0.f);

	UpdateLogs(bForce);
	UpdateEffects(Flame, FireStarter->GetFlame() * FuelScale);
}

void ACampfireStation::PutInPlace(AChannelMaterialItem& Item)
{
	const FChannelState* State = GetChannelState();
	const float Gauge = State && State->Gauges.IsValidIndex(FuelGaugeIndex) ? State->Gauges[FuelGaugeIndex] : 0.f;

	FCampfireLogOnWay Log;
	Log.Item = &Item;
	Log.Material = Item.GetMaterial();
	//화면용 연료량은 늦게 따라오므로 실제 게이지끼리 비교
	Log.OldFuel = LastGauge < 0.f ? Gauge : LastGauge;
	Log.NewFuel = Gauge;
	LastGauge = Gauge;

	const TConstArrayView<FCampfireLogSlot> Slots = MakeArrayView(LogSlots.GetData(), FMath::Min(LogSlots.Num(), LogPoses.Num()));
	Log.SlotIndex = FindLogSlot(Slots, Log.OldFuel, Log.NewFuel, FindTakenSlots(true));

	//갓 놓은 자리를 빼고는 되살아날 자리가 없으면, 위쪽 장작을 뚫고 내려가지 않게 그 자리들도 후보에 넣음
	if (Log.SlotIndex == INDEX_NONE || GetBurn(Slots[Log.SlotIndex], Log.OldFuel) <= GetBurn(Slots[Log.SlotIndex], Log.NewFuel))
	{
		Log.SlotIndex = FindLogSlot(Slots, Log.OldFuel, Log.NewFuel, FindTakenSlots(false));
	}

	if (Log.SlotIndex != INDEX_NONE)
	{
		Log.Pose = GetPlacedPose(Item, Log.SlotIndex);
	}

	LogsOnWay.Add(Log);

	//연기와 불티는 장작이 불에 닿을 때 치솟음
	Item.OnArrived.BindUObject(this, &ACampfireStation::LandLog, TWeakObjectPtr<AChannelMaterialItem>(&Item));
	Item.PutDown(GetPutDownTarget(Item, Log));
}

int32 ACampfireStation::FindLogSlot(TConstArrayView<FCampfireLogSlot> Slots, float OldFuel, float NewFuel, TConstArrayView<int32> Busy)
{
	int32 Best = INDEX_NONE;
	float BestScore = 0.f;

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Busy.Contains(Index))
		{
			continue;
		}

		const float OldBurn = GetBurn(Slots[Index], OldFuel);
		const float NewBurn = GetBurn(Slots[Index], NewFuel);
		const bool bEmpty = OldBurn >= 1.f && NewBurn < 1.f;
		const float Score = OldBurn - NewBurn + (bEmpty ? 1.f : 0.f);

		//차이가 없으면 손이 닿기 쉬운 위쪽 자리
		const bool bHigher = Best != INDEX_NONE && FMath::IsNearlyEqual(Score, BestScore) && Slots[Index].Transform.GetLocation().Z > Slots[Best].Transform.GetLocation().Z;

		if (Best == INDEX_NONE || bHigher || (Score > BestScore && !FMath::IsNearlyEqual(Score, BestScore)))
		{
			Best = Index;
			BestScore = Score;
		}
	}

	return Best;
}

TArray<int32> ACampfireStation::FindSpeciesSlots(TConstArrayView<FCampfireLogSlot> Slots, float OldFuel, float NewFuel, int32 PlacedSlot, TConstArrayView<int32> Kept)
{
	TArray<int32> Result;

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const bool bRefilled = GetBurn(Slots[Index], OldFuel) >= 1.f && GetBurn(Slots[Index], NewFuel) < 1.f;

		if (Index == PlacedSlot || (bRefilled && !Kept.Contains(Index)))
		{
			Result.Add(Index);
		}
	}

	return Result;
}

TArray<int32> ACampfireStation::FindTakenSlots(bool bWithFresh) const
{
	TArray<int32> Taken;

	for (const FCampfireLogOnWay& Log : LogsOnWay)
	{
		Taken.Add(Log.SlotIndex);
	}

	if (!bWithFresh)
	{
		return Taken;
	}

	for (int32 Index = 0; Index < FreshLogs.Num(); ++Index)
	{
		if (FreshLogs[Index] > 0.f)
		{
			Taken.AddUnique(Index);
		}
	}

	return Taken;
}

FTransform ACampfireStation::GetPlacedPose(const AChannelMaterialItem& Item, int32 SlotIndex) const
{
	const FTransform& Pose = LogPoses[SlotIndex];
	const UStaticMesh* Mesh = LogSlots[SlotIndex].Mesh;

	//장작의 길이 방향은 X. 든 방향과 반대쪽을 보면 가운데를 축으로 앞뒤를 바꿔 크게 도는 것을 막음
	if (!Mesh || ((Pose * FireRoot->GetComponentTransform()).GetRotation().GetAxisX() | Item.GetActorForwardVector()) >= 0.)
	{
		return Pose;
	}

	const FQuat Flip(FVector::UpVector, UE_DOUBLE_PI);
	const FVector Center = Mesh->GetBoundingBox().GetCenter();
	return FTransform(Flip, Center - Flip.RotateVector(Center)) * Pose;
}

FTransform ACampfireStation::GetPutDownTarget(const AChannelMaterialItem& Item, const FCampfireLogOnWay& Log) const
{
	const UStaticMesh* Mesh = LogSlots.IsValidIndex(Log.SlotIndex) ? LogSlots[Log.SlotIndex].Mesh.Get() : nullptr;

	if (!Mesh)
	{
		//불꽃에 가려 사라지는 순간이 보이지 않는 높이
		return FTransform(Item.GetActorQuat(), FireRoot->GetComponentLocation() + FVector(0., 0., 12.), Item.GetActorScale3D());
	}

	const FTransform ToWorld = Log.Pose * FireRoot->GetComponentTransform();
	const FBox SlotBox = Mesh->GetBoundingBox();
	const FBox ItemBox = Item.GetScaledLocalBounds();
	const FVector ItemScale = Item.GetActorScale3D();
	const FVector Scale = SlotBox.GetSize() * ToWorld.GetScale3D() / (ItemBox.GetSize() / ItemScale).ComponentMax(FVector::OneVector);
	const FVector ItemCenter = ItemBox.GetCenter() / ItemScale * Scale;
	const FQuat Rotation = ToWorld.GetRotation();
	return FTransform(Rotation, ToWorld.TransformPosition(SlotBox.GetCenter()) - Rotation.RotateVector(ItemCenter), Scale);
}

void ACampfireStation::LandLog(TWeakObjectPtr<AChannelMaterialItem> Item)
{
	const int32 Index = LogsOnWay.IndexOfByPredicate([&Item](const FCampfireLogOnWay& Log) { return Log.Item == Item; });

	if (Index != INDEX_NONE)
	{
		ApplyLog(Index);
		//물체가 사라지는 프레임에 바로 그 자리의 장작이 보여야 끊기지 않음
		UpdateLogs(false);
	}
}

void ACampfireStation::ApplyLog(int32 Index)
{
	const FCampfireLogOnWay Placed = LogsOnWay[Index];
	LogsOnWay.RemoveAt(Index);

	//꺼진 불에서는 연기와 불티가 치솟지 않음
	if (!bWasOut)
	{
		RefillBurst = 1.f;
	}

	const UFirewoodDefinition* Wood = Cast<UFirewoodDefinition>(Placed.Material.Get());

	//연기와 불티는 가장 나중에 넣은 장작을 따름
	if (!Placed.bNewerPlaced)
	{
		SmokeScale = Wood ? Wood->SmokeScale : 1.f;
		SparkScale = Wood ? Wood->SparkScale : 1.f;
	}

	//LogsOnWay는 넣은 순서이므로 앞에 남은 것이 먼저 넣은 장작
	for (int32 Earlier = 0; Earlier < Index; ++Earlier)
	{
		LogsOnWay[Earlier].bNewerPlaced = true;
	}

	//수종 재질이 없으면 메시의 기본 재질로 되돌림
	UMaterialInterface* SpeciesMaterial = Wood ? Wood->LogMaterial.Get() : nullptr;
	const int32 Count = FMath::Min(LogMeshes.Num(), LogSlots.Num());

	for (const int32 Slot : FindSpeciesSlots(MakeArrayView(LogSlots.GetData(), Count), Placed.OldFuel, Placed.NewFuel, Placed.SlotIndex, FindTakenSlots(true)))
	{
		LogMeshes[Slot]->SetMaterial(0, SpeciesMaterial);
	}

	if (LogMeshes.IsValidIndex(Placed.SlotIndex))
	{
		FreshLogs[Placed.SlotIndex] = 1.f;
		LogPoses[Placed.SlotIndex] = Placed.Pose;
		SetBurnOriginData(LogMeshes[Placed.SlotIndex], Placed.Pose);
		//타는 정도가 그대로여도 새로 놓인 모습을 반영
		ShownBurns[Placed.SlotIndex] = -1.f;
	}
}

void ACampfireStation::OnProgressLoaded()
{
	//저장하지 않는 연출 값은 불러온 상태와 무관하므로 기본으로 되돌리고, 불러온 게이지에서 바로 시작
	SmokeScale = 1.f;
	SparkScale = 1.f;
	RefillBurst = 0.f;
	DouseSmoke = 0.f;
	bRainedOutAsleep = false;
	ShownFuel = -1.f;
	LastGauge = -1.f;
	LogsOnWay.Reset();
	FreshLogs.Init(0.f, FreshLogs.Num());
	ChoppingBlock->Clear();
	FireStarter->Clear();

	for (int32 Index = 0; Index < LogMeshes.Num(); ++Index)
	{
		LogMeshes[Index]->SetMaterial(0, nullptr);

		//뒤집어 놓았던 장작도 원래 방향으로
		if (LogSlots.IsValidIndex(Index) && LogPoses.IsValidIndex(Index))
		{
			LogPoses[Index] = FTransform(LogSlots[Index].Transform.GetRotation(), LogSlots[Index].Transform.GetLocation());
			SetBurnOriginData(LogMeshes[Index], LogPoses[Index]);
		}
	}
}

bool ACampfireStation::IsMaterialPlaced(const UChannelMaterialDefinition& Material) const
{
	return ChoppingBlock->GetBlock() == &Material || Super::IsMaterialPlaced(Material);
}

int32 ACampfireStation::GetDisplayedStock(const UChannelMaterialDefinition& Material) const
{
	return FMath::Max(Super::GetDisplayedStock(Material) - ChoppingBlock->GetFlyingCount(Material), 0);
}

FText ACampfireStation::GetBareHandPrompt() const
{
	const FChannelState* State = GetChannelState();

	if (!State)
	{
		return FText::GetEmpty();
	}

	return UCampfireBehavior::IsOut(*State) ? NSLOCTEXT("CampfireStation", "Ignite", "불 붙이기") : NSLOCTEXT("CampfireStation", "PutOut", "불 끄기");
}

FText ACampfireStation::GetBareHandBlockReason() const
{
	const FChannelState* State = GetChannelState();

	if (!State)
	{
		return FText::GetEmpty();
	}

	switch (GetCampfireBehavior().GetIgniteBlock(MakeContext(), *State))
	{
	case EIgniteBlock::NoFuel:
		return NSLOCTEXT("CampfireStation", "IgniteNoFuel", "먼저 장작을 넣어 주세요");
	case EIgniteBlock::Rain:
		return NSLOCTEXT("CampfireStation", "IgniteRain", "비가 그친 뒤 붙여 주세요");
	default:
		return FText::GetEmpty();
	}
}

float ACampfireStation::GetBareHandHoldTime() const
{
	const FChannelState* State = GetChannelState();
	return State && !UCampfireBehavior::IsOut(*State) ? StreamInteraction::Confirm : FireStarter->GetHoldTime();
}

FName ACampfireStation::GetBareHandSubject() const
{
	const FChannelState* State = GetChannelState();
	return State && !UCampfireBehavior::IsOut(*State) ? StreamAction::PutOut : StreamAction::Ignite;
}

void ACampfireStation::InteractBareHand(AStreamPlayerCharacter& Interactor)
{
	FChannelState* State = FindState();

	if (!State)
	{
		return;
	}

	if (UCampfireBehavior::IsOut(*State))
	{
		if (GetCampfireBehavior().Ignite(MakeContext(), *State))
		{
			//옮겨붙으며 달아오른 숯불이 이어지게 함
			EmberHeat = FMath::Max(EmberHeat, FireStarter->GetGlow());
			DEBUG_LOG(TEXT("직접 불을 붙임"));
			RecordAction(StreamAction::Ignite);
			RefreshBroadcastState();
		}

		return;
	}

	UCampfireBehavior::PutOut(*State);

	//직접 끈 불은 안내하지 않으므로 다음 Tick보다 먼저 반영
	StartDouse();
	DEBUG_LOG(TEXT("직접 불을 끔"));
	RefreshBroadcastState();
}

float ACampfireStation::GetLightPhaseScale() const
{
	return GameClock ? LightPhaseScale.Blend(GameClock->GetPhaseWeights()) : 1.f;
}

void ACampfireStation::StartDouse()
{
	bWasOut = true;
	bDoused = true;
	DouseSmoke = 1.f;
}

void ACampfireStation::UpdateOut(bool bOut, bool bFirst)
{
	if (bOut == bWasOut && !bFirst)
	{
		return;
	}

	bWasOut = bOut;
	bDoused = false;

	if (bFirst)
	{
		return;
	}

	if (!bOut)
	{
		//막 붙인 불은 작은 불꽃에서 시작
		ShownFire = FMath::Max(ShownFire, IgniteFlame);
		return;
	}

	const FChannelState* State = GetChannelState();

	//연료가 남았는데 저절로 꺼졌으면 비 때문
	if (State && State->Gauges.IsValidIndex(FuelGaugeIndex) && State->Gauges[FuelGaugeIndex] > 0.f)
	{
		StartDouse();

		//자는 동안의 사고는 기상 뒤 리포트로 알림
		if (!MakeContext().IsAsleep())
		{
			ShowRainedOutMessage();
		}
		else
		{
			bRainedOutAsleep = !GetProgress()->FindChannel(Definition->ChannelId);
		}
	}
}

const UCampfireBehavior& ACampfireStation::GetCampfireBehavior() const
{
	const UCampfireBehavior* Behavior = Cast<UCampfireBehavior>(&Definition->GetBehavior());
	return Behavior ? *Behavior : *GetDefault<UCampfireBehavior>();
}

#if !UE_BUILD_SHIPPING
void ACampfireStation::DebugToggleFire()
{
	FChannelState* State = FindState();

	//연료가 없으면 붙일 수도 끌 수도 없음
	if (!State || (State->Gauges.IsValidIndex(FuelGaugeIndex) && State->Gauges[FuelGaugeIndex] <= 0.f))
	{
		return;
	}

	if (!UCampfireBehavior::PutOut(*State))
	{
		State->Campfire = FCampfireState();
	}
	else
	{
		StartDouse();
	}

	RefreshBroadcastState();
}

void ACampfireStation::DebugSetDampness(float Dampness)
{
	FChannelState* State = FindState();

	if (!State || UCampfireBehavior::IsOut(*State))
	{
		return;
	}

	if (Dampness >= 1.f)
	{
		//다 젖으면 꺼지는 규칙과 맞춤
		UCampfireBehavior::PutOut(*State);
		RefreshBroadcastState();
		return;
	}

	State->Campfire.Dampness = FMath::Max(Dampness, 0.f);
}
#endif

bool ACampfireStation::HasRoomForPieces(const UFirewoodBlockDefinition& Block) const
{
	const FChannelState* State = GetChannelState();
	return State && Block.HasRoomForPieces(*State);
}

bool ACampfireStation::FinishBlock(const UFirewoodBlockDefinition& Block)
{
	FChannelState* State = FindState();

	if (!State || !Block.Finish(*State))
	{
		return false;
	}

	DEBUG_LOG(TEXT("장작 패기: %s, 누적 %d개"), *Block.MaterialId.ToString(), State->ActionCounts.FindRef(UFirewoodBlockDefinition::ChopActionName));
	AnnounceFirewood(true);
	return true;
}

void ACampfireStation::AnnounceFirewood(bool bReachedNow) const
{
	const FChannelState* State = GetChannelState();
	const UShopSubsystem* Shop = GetWorld()->GetSubsystem<UShopSubsystem>();

	if (!State || !Shop)
	{
		return;
	}

	const FName Action = UFirewoodBlockDefinition::ChopActionName;
	const int32 Count = State->ActionCounts.FindRef(Action);

	for (const UShopItemDefinition* Item : Shop->GetItems())
	{
		if (!Item || Item->Channel != Definition || Item->RequiredAction != Action || (bReachedNow ? Item->RequiredActionCount != Count : Item->RequiredActionCount > Count))
		{
			continue;
		}

		//튜토리얼 동안 잠긴 항목은 튜토리얼이 끝날 때 알림
		if (Shop->CheckPurchase(*Item) != EPurchaseResult::TutorialLocked)
		{
			ShowMessage(NSLOCTEXT("CampfireStation", "FirewoodUnlocked", "이제 장작 묶음을 살 수 있습니다"));
			return;
		}
	}
}

void ACampfireStation::ShowRainedOutMessage() const
{
	ShowMessage(NSLOCTEXT("CampfireStation", "RainedOut", "비에 젖어 모닥불이 꺼졌습니다"));
}

void ACampfireStation::HandleSleepEnded()
{
	const FChannelState* State = GetChannelState();

	if (bRainedOutAsleep && State && State->Campfire.bOut)
	{
		ShowRainedOutMessage();
	}

	bRainedOutAsleep = false;
}

void ACampfireStation::ShowMessage(const FText& Text) const
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();

	if (AStreamInteractionHUD* Hud = Controller ? Controller->GetHUD<AStreamInteractionHUD>() : nullptr)
	{
		Hud->ShowMessage(Text);
	}
}

int32 ACampfireStation::FindStageIndex() const
{
	const int32 Override = CVarCampfireStageOverride.GetValueOnGameThread();

	if (Override > 0)
	{
		return FMath::Min(Override, PitStages.Num()) - 1;
	}

	const UStreamProgressSubsystem* Purchases = GetProgress();
	int32 Found = INDEX_NONE;

	for (int32 Index = 0; Index < PitStages.Num(); ++Index)
	{
		const UShopItemDefinition* Item = PitStages[Index].RequiredItem;

		if (!Item || (Purchases && Purchases->GetPurchaseCount(Item->ItemId) > 0))
		{
			Found = Index;
		}
	}

	return Found;
}

void ACampfireStation::ApplyStage(int32 NewIndex)
{
	StageIndex = NewIndex;

	if (!PitStages.IsValidIndex(NewIndex))
	{
		return;
	}

	const FCampfirePitStage& Stage = PitStages[NewIndex];
	PitMesh->SetStaticMesh(Stage.PitMesh);
	FireRoot->SetRelativeLocation(FVector(0.f, 0.f, Stage.FireHeight));
	FireRoot->SetRelativeScale3D(FVector(Stage.FireScale));
	FireLight->SetAttenuationRadius(BaseLightRadius * Stage.FireScale);

	FVector CameraLocation = BroadcastCamera->GetRelativeLocation();
	CameraLocation.Z = BaseCameraHeight + Stage.CameraRaise;
	BroadcastCamera->SetRelativeLocation(CameraLocation);
	PlaceCameraParts();

	DEBUG_LOG(TEXT("화로 단계 %d 적용"), NewIndex + 1);
}

float ACampfireStation::GetBurn(const FCampfireLogSlot& Slot, float Fuel)
{
	return FMath::Clamp((Slot.BurnStart - Fuel) / FMath::Max(Slot.BurnStart - Slot.BurnEnd, 0.01f), 0.f, 1.f);
}

void ACampfireStation::SetBurnOriginData(UStaticMeshComponent* Log, const FTransform& Pose) const
{
	const UStaticMesh* Mesh = Log->GetStaticMesh();

	if (!Mesh)
	{
		return;
	}

	//재질은 메시 로컬 좌표로 거리를 재므로 타면서 줄어드는 배율과 무관하게 무늬가 고정됨
	const FVector Origin = Pose.InverseTransformPositionNoScale(BurnOrigin);
	const FBox Box = Mesh->GetBoundingBox();
	const double Nearest = FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Origin));
	double FarthestSquared = 0.;

	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector Point((Corner & 1) ? Box.Max.X : Box.Min.X, (Corner & 2) ? Box.Max.Y : Box.Min.Y, (Corner & 4) ? Box.Max.Z : Box.Min.Z);
		FarthestSquared = FMath::Max(FarthestSquared, FVector::DistSquared(Point, Origin));
	}

	const double Reach = FMath::Max(FMath::Sqrt(FarthestSquared) - Nearest, 1.);
	Log->SetCustomPrimitiveDataVector4(BurnOriginDataIndex, FVector4(Origin.X, Origin.Y, Origin.Z, Nearest));
	Log->SetCustomPrimitiveDataFloat(BurnReachDataIndex, static_cast<float>(1. / Reach));
}

float ACampfireStation::GetShownHeat() const
{
	return FMath::Max(EmberHeat, FireStarter->GetGlow());
}

void ACampfireStation::UpdateLogs(bool bForce)
{
	const float Heat = GetShownHeat();
	const bool bHeatChanged = bForce || FMath::Abs(Heat - ShownEmberHeat) > HeatStep || (Heat <= 0.f && ShownEmberHeat > 0.f);

	if (bHeatChanged)
	{
		ShownEmberHeat = Heat;
		EmberBed->SetCustomPrimitiveDataFloat(EmberHeatDataIndex, Heat);
	}

	//플레이 중 자리 데이터가 바뀌어 개수가 달라져도 범위를 넘지 않게 함
	const int32 Count = FMath::Min3(LogMeshes.Num(), LogSlots.Num(), ShownBurns.Num());

	for (int32 Index = 0; Index < Count; ++Index)
	{
		UStaticMeshComponent* Log = LogMeshes[Index];
		const FCampfireLogSlot& Slot = LogSlots[Index];
		const float Burn = GetBurn(Slot, ShownFuel) * (1.f - FreshLogs[Index]);

		if (bHeatChanged)
		{
			Log->SetCustomPrimitiveDataFloat(LogHeatDataIndex, Heat);
		}

		//양 끝 값(새 장작, 다 탄 장작)은 작은 변화라도 정확히 반영
		const bool bReachedEnd = (Burn <= 0.f || Burn >= 1.f) && Burn != ShownBurns[Index];

		if (!bForce && !bReachedEnd && FMath::Abs(Burn - ShownBurns[Index]) < BurnStep)
		{
			continue;
		}

		ShownBurns[Index] = Burn;
		Log->SetVisibility(Burn < 1.f);
		Log->SetCustomPrimitiveDataFloat(BurnDataIndex, Burn);

		//숯이 된 뒤부터 가늘어지며 숯불 쪽으로 내려앉음. 장작의 길이 방향은 X
		const float Shrink = FMath::SmoothStep(0.45f, 1.f, Burn);
		const float Thickness = FMath::Lerp(1.f, BurntThickness, Shrink);
		FTransform Transform = LogPoses[Index];
		Transform.SetScale3D(FVector(FMath::Lerp(1.f, BurntLength, Shrink), Thickness, Thickness));
		Transform.AddToTranslation(FVector(0.f, 0.f, -BurntSink * Shrink));
		Log->SetRelativeTransform(Transform);
	}
}

void ACampfireStation::UpdateEffects(float Flame, float CatchFlame)
{
	const float ShownFlame = FMath::Max(Flame, CatchFlame);
	const float Density = FMath::Clamp(CVarCampfireEffectDensity.GetValueOnGameThread(), 0.f, 1.f);

	//막 붙었거나 비에 젖은 불은 불꽃이 작은 대신 연기가 많음
	const float WeakSmoke = bWasOut ? 0.f : 1.2f * (1.f - ShownFire);

	//불이 꺼져도 숯불이 식을 때까지 연기가 남고, 새 장작을 넣은 직후에는 연기와 불똥이 늚. 젖어서 꺼지면 김이 한동안 피어오름
	const float Smoke = FMath::Min(SmokeScale * FMath::Max(ShownFlame, 0.4f * EmberHeat) + 0.6f * RefillBurst + FMath::Max(WeakSmoke, FireStarter->GetSmoke()) + MaxEffectAmount * DouseSmoke, MaxEffectAmount);
	const float Sparks = FMath::Min(SparkScale * Flame + RefillBurst + FireStarter->GetSparks(), MaxEffectAmount);

	DriveEffect(*FlameEffect, bFlameOn, ShownFlame, Density);
	DriveEffect(*SmokeEffect, bSmokeOn, Smoke, Density);
	DriveEffect(*SparkEffect, bSparkOn, Sparks, Density);

	//노이즈는 256마다 되풀이되므로 그 주기로 접어, 오래 켜 둬도 float 정밀도가 떨어지지 않게 함
	const double Seconds = GetWorld()->GetTimeSeconds() * FlickerSpeed;
	const float SlowTime = static_cast<float>(FMath::Fmod(Seconds, 256.0));
	const float FastTime = static_cast<float>(FMath::Fmod(Seconds * 2.7 + 31.4, 256.0));
	const float Flicker = 1.f + FlickerAmount * (0.65f * FMath::PerlinNoise1D(SlowTime) + 0.35f * FMath::PerlinNoise1D(FastTime));
	const float Level = FMath::Max(ShownFlame, EmberLightRatio * GetShownHeat());
	const float Size = PitStages.IsValidIndex(StageIndex) ? PitStages[StageIndex].FireScale : 1.f;
	FireLight->SetIntensity(LightIntensity * GetLightPhaseScale() * Size * Level * Flicker);
	FireLight->SetCastShadows(CVarCampfireLightShadows.GetValueOnGameThread() != 0);

	DriveAudio(*FireLoopAudio, Flame);
	DriveAudio(*CrackleAudio, FMath::Min(SparkScale * Flame, 1.f));
}

void ACampfireStation::StopEffects()
{
	if (ShownFuel < 0.f && !bFlameOn && !bSmokeOn && !bSparkOn)
	{
		return;
	}

	FireStarter->Clear();

	//다시 열리면 그때의 상태에서 바로 시작
	ShownFuel = -1.f;
	LastGauge = -1.f;
	DriveEffect(*FlameEffect, bFlameOn, 0.f, 0.f);
	DriveEffect(*SmokeEffect, bSmokeOn, 0.f, 0.f);
	DriveEffect(*SparkEffect, bSparkOn, 0.f, 0.f);
	FireLight->SetIntensity(0.f);
	DriveAudio(*FireLoopAudio, 0.f);
	DriveAudio(*CrackleAudio, 0.f);
}
