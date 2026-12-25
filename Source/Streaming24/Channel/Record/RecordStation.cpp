//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordStation.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/MaterialRefillComponent.h"
#include "Channel/MaterialStorageComponent.h"
#include "Channel/Record/RecordBehavior.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordStation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordStation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

static TAutoConsoleVariable<float> CVarRecordGaugeOverride(TEXT("Stream.Record.GaugeOverride"), -1.f, TEXT("턴테이블이 보여 주는 남은 재생 시간 강제 (0~1, -1이면 실제 게이지). 화면만 바뀌고 게이지는 그대로"), ECVF_Cheat);
static TAutoConsoleVariable<int32> CVarRecordGenreOverride(TEXT("Stream.Record.GenreOverride"), 0, TEXT("턴테이블에 보이는 장르 강제 (채널 재료 순서대로 1부터, 0이면 실제 상태). 화면만 바뀌고 시청자 배율은 그대로"), ECVF_Cheat);

namespace
{
	constexpr int32 LabelMaterialIndex = 1;

	//톤암과 목표의 차이가 이보다 크면 바늘을 들고 옮김
	constexpr float ArmFollowTolerance = 2.f;

	//바늘을 내린 채 홈을 따라가는 속도(초당 각도). 배속에서도 튀지 않고 따라감
	constexpr float ArmTrackSpeed = 2.f;

	//판을 바꿀 때 축에서 빠질 때까지 먼저 똑바로 드는 높이
	constexpr float DiscRise = 6.f;

	//조준 상자가 이웃 칸과 겹치지 않게 줄이는 비율
	constexpr float PickWidthRatio = 0.95f;

	//조준 상자는 재킷과 같은 크기
	constexpr float PickHeight = 31.4f;
	constexpr float CubeMeshSize = 100.f;

	//책장의 충돌 상자가 재킷 앞면보다 튀어나와 있어 조준 상자를 그 앞까지 내미는 거리
	constexpr float PickForward = 1.6f;
}

ARecordStation::ARecordStation()
{
	PrimaryActorTick.bCanEverTick = true;

	BodyMesh = CreateDefaultSubobject<UMaterialRefillComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(SceneRoot);

	PlatterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatterMesh"));
	PlatterMesh->SetupAttachment(BodyMesh);
	PlatterMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	PlatterMesh->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;

	//옮길 때 플래터의 도는 각도를 따라가지 않도록 본체에 붙이고 각도만 함께 맞춤
	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	DiscMesh->SetupAttachment(BodyMesh);
	DiscMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	DiscMesh->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;

	ArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmMesh"));
	ArmMesh->SetupAttachment(BodyMesh);
	ArmMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	StandMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StandMesh"));
	StandMesh->SetupAttachment(SceneRoot);
	StandMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	JacketMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JacketMesh"));
	JacketMesh->SetupAttachment(StandMesh);
	JacketMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	ShelfRackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShelfRackMesh"));
	ShelfRackMesh->SetupAttachment(SceneRoot);
	ShelfRackMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	//창가 책상을 찍으므로 그림자가 없으면 낮에 책상이 하얗게 뜸
	BroadcastCamera->SetNeedsShadows(true);
}

void ARecordStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	//에디터에서도 부품이 제자리에 보이게 함
	PlaceMachineParts();
	PlaceSwapMeshes();
}

void ARecordStation::BeginPlay()
{
	Super::BeginPlay();

	BuildShelf();
}

void ARecordStation::BuildShelf()
{
	if (!Definition)
	{
		return;
	}

	const int32 Count = Definition->Materials.Num();
	ShelfJackets.Init(nullptr, Count);
	ShownStocks.Init(0, Count);

	for (int32 Index = 0; Index < Count; ++Index)
	{
		URecordDefinition* Record = Cast<URecordDefinition>(Definition->Materials[Index]);

		if (!Record)
		{
			DEBUG_LOG(TEXT("%s: Materials[%d]가 URecordDefinition이 아니라 책장에 놓지 않음"), *GetName(), Index);
			continue;
		}

		const FVector SlotCenter((Index - (Count - 1) * 0.5f) * ShelfSlotPitch, 0.f, 0.f);

		UMaterialStorageComponent* Storage = NewObject<UMaterialStorageComponent>(this);
		Storage->SetStoredMaterial(Record);
		Storage->SetStaticMesh(ShelfPickMesh);
		Storage->SetupAttachment(ShelfRackMesh);
		Storage->SetRelativeLocation(SlotCenter + JacketInSlot.GetLocation() + FVector(0.f, PickForward, PickHeight * 0.5f));
		Storage->SetRelativeScale3D(FVector(ShelfSlotPitch * PickWidthRatio, PickHeight, PickHeight) / CubeMeshSize);

		//조준만 받고 플레이어는 막지 않음
		Storage->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Storage->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Storage->SetCollisionResponseToAllChannels(ECR_Ignore);
		Storage->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Storage->SetHiddenInGame(true);
		Storage->SetCastShadow(false);
		Storage->RegisterComponent();

		UInstancedStaticMeshComponent* Jackets = NewObject<UInstancedStaticMeshComponent>(this);
		Jackets->SetStaticMesh(JacketMesh->GetStaticMesh());
		Jackets->SetMaterial(0, Record->JacketMaterial);
		Jackets->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Jackets->SetupAttachment(ShelfRackMesh);
		Jackets->SetRelativeLocation(SlotCenter);
		Jackets->RegisterComponent();
		ShelfJackets[Index] = Jackets;
	}
}

void ARecordStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!GetChannelState())
	{
		bStarted = false;
		return;
	}

	if (!bStarted)
	{
		StartFromState();
	}

	UpdateSwap(DeltaSeconds);
	UpdateMachine(DeltaSeconds);
	UpdateShelf();
}

void ARecordStation::OnMaterialUsed(const UChannelMaterialDefinition& Material)
{
	bSwapRequested = true;
}

void ARecordStation::OnProgressLoaded()
{
	bStarted = false;
}

float ARecordStation::GetPlayGauge() const
{
	const float Override = CVarRecordGaugeOverride.GetValueOnGameThread();

	if (Override >= 0.f)
	{
		return FMath::Min(Override, 1.f);
	}

	const FChannelState* State = GetChannelState();
	return State && State->Gauges.IsValidIndex(PlayGaugeIndex) ? FMath::Clamp(State->Gauges[PlayGaugeIndex], 0.f, 1.f) : 0.f;
}

const URecordDefinition* ARecordStation::FindWantedRecord() const
{
	const int32 Override = CVarRecordGenreOverride.GetValueOnGameThread() - 1;

	if (Definition->Materials.IsValidIndex(Override))
	{
		if (const URecordDefinition* Record = Cast<URecordDefinition>(Definition->Materials[Override]))
		{
			return Record;
		}
	}

	return URecordBehavior::FindLoadedRecord(*Definition, *GetChannelState());
}

void ARecordStation::ApplyRecord(const URecordDefinition* Record)
{
	ShownRecord = Record;
	DiscMesh->SetVisibility(Record != nullptr);
	JacketMesh->SetVisibility(Record != nullptr);

	if (Record)
	{
		DiscMesh->SetMaterial(LabelMaterialIndex, Record->LabelMaterial);
		JacketMesh->SetMaterial(0, Record->JacketMaterial);
	}
}

float ARecordStation::GetPlayYaw(float Gauge) const
{
	const float Played = FMath::Frac((1.f - Gauge) * RepeatCount);
	return FMath::Lerp(Machine.ArmStartYaw, Machine.ArmEndYaw, Played);
}

void ARecordStation::StartFromState()
{
	bStarted = true;
	bSwapRequested = false;
	SwapPhase = ERecordSwapPhase::None;
	SwapAlpha = 0.f;
	SetDiscShadowMoving(false);
	ApplyRecord(FindWantedRecord());

	const float Gauge = GetPlayGauge();
	const bool bPlaying = Gauge > 0.f && ShownRecord;
	SpinSpeed = bPlaying ? SpinDegreesPerSecond : 0.f;
	ArmYaw = bPlaying ? GetPlayYaw(Gauge) : 0.f;
	ArmLift = 0.f;
	PlaceSwapMeshes();
	PlaceMachineParts();
}

void ARecordStation::UpdateSwap(float DeltaSeconds)
{
	const URecordDefinition* Wanted = FindWantedRecord();
	bSwapRequested |= Wanted != ShownRecord;

	switch (SwapPhase)
	{
	case ERecordSwapPhase::None:

		//톤암이 거치대로 돌아가고 플래터가 멈춘 뒤에 판을 만짐
		if (!bSwapRequested || ArmYaw > 0.f || ArmLift > 0.f || SpinSpeed > 0.f)
		{
			return;
		}

		SwapPhase = ERecordSwapPhase::TakeOff;
		SetDiscShadowMoving(true);
		break;
	case ERecordSwapPhase::TakeOff:
		SwapAlpha = FMath::Min(SwapAlpha + DeltaSeconds / SwapTime, 1.f);

		if (SwapAlpha >= 1.f)
		{
			bSwapRequested = false;
			ApplyRecord(Wanted);
			SwapPhase = ERecordSwapPhase::PutOn;
		}

		break;
	case ERecordSwapPhase::PutOn:
		SwapAlpha = FMath::Max(SwapAlpha - DeltaSeconds / SwapTime, 0.f);

		if (SwapAlpha <= 0.f)
		{
			SwapPhase = ERecordSwapPhase::None;
			SetDiscShadowMoving(false);
		}

		break;
	}

	PlaceSwapMeshes();
}

void ARecordStation::UpdateMachine(float DeltaSeconds)
{
	const float Gauge = GetPlayGauge();
	const bool bPlaying = Gauge > 0.f && ShownRecord && SwapPhase == ERecordSwapPhase::None && !bSwapRequested;
	const float SpinTarget = bPlaying ? SpinDegreesPerSecond : 0.f;

	//멈출 때는 바늘을 먼저 들고, 틀 때는 제 속도가 된 뒤에 바늘을 옮김
	const bool bArmOnRest = ArmYaw <= 0.f;

	if (bPlaying || bArmOnRest)
	{
		SpinSpeed = FMath::FInterpConstantTo(SpinSpeed, SpinTarget, DeltaSeconds, SpinDegreesPerSecond / SpinUpTime);
	}

	const float ArmTarget = bPlaying && SpinSpeed >= SpinDegreesPerSecond ? GetPlayYaw(Gauge) : 0.f;
	const float Distance = FMath::Abs(ArmTarget - ArmYaw);

	//한 번 들었으면 목표에 닿은 뒤에 내림
	const bool bMoveLifted = Distance > ArmFollowTolerance || (ArmLift > 0.f && Distance > 0.1f);
	ArmLift = FMath::FInterpConstantTo(ArmLift, bMoveLifted ? 1.f : 0.f, DeltaSeconds, 1.f / ArmLiftTime);

	if (!bMoveLifted)
	{
		ArmYaw = FMath::FInterpConstantTo(ArmYaw, ArmTarget, DeltaSeconds, ArmTrackSpeed);
	}
	else if (ArmLift >= 1.f)
	{
		ArmYaw = FMath::FInterpConstantTo(ArmYaw, ArmTarget, DeltaSeconds, ArmSwingSpeed);
	}

	SpinAngle = FMath::Fmod(SpinAngle + SpinSpeed * DeltaSeconds, 360.f);
	PlaceMachineParts();
}

void ARecordStation::UpdateShelf()
{
	for (int32 Index = 0; Index < ShelfJackets.Num(); ++Index)
	{
		UInstancedStaticMeshComponent* Jackets = ShelfJackets[Index];

		if (!Jackets)
		{
			continue;
		}

		const int32 Stock = FMath::Min(GetAvailableStock(*Definition->Materials[Index]), MaxJacketsPerSlot);

		if (Stock == ShownStocks[Index])
		{
			continue;
		}

		ShownStocks[Index] = Stock;
		TArray<FTransform> Transforms;
		Transforms.Reserve(Stock);

		for (int32 Jacket = 0; Jacket < Stock; ++Jacket)
		{
			FTransform Transform = JacketInSlot;
			Transform.AddToTranslation(FVector((Jacket - (Stock - 1) * 0.5f) * ShelfJacketGap, 0.f, 0.f));
			Transforms.Add(Transform);
		}

		Jackets->ClearInstances();
		Jackets->AddInstances(Transforms, false);
	}
}

void ARecordStation::PlaceSwapMeshes()
{
	//판은 축에서 빠진 뒤에, 재킷은 처음부터 부드럽게 출발
	const float Rise = FMath::SmoothStep(0.f, 0.35f, SwapAlpha);
	const float Move = FMath::InterpEaseIn(0.f, 1.f, FMath::GetRangePct(0.25f, 1.f, FMath::Max(SwapAlpha, 0.25f)), 2.f);
	DiscMesh->SetRelativeLocation(Machine.DiscLocation + FVector(0.f, 0.f, DiscRise * Rise) + DiscSwapOffset * Move);

	FTransform Jacket = JacketOnStand;
	Jacket.AddToTranslation(JacketSwapOffset * FMath::InterpEaseIn(0.f, 1.f, SwapAlpha, 2.f));
	JacketMesh->SetRelativeTransform(Jacket);
}

void ARecordStation::PlaceMachineParts()
{
	const FQuat Spin(FVector::ZAxisVector, FMath::DegreesToRadians(SpinAngle));
	PlatterMesh->SetRelativeLocationAndRotation(Machine.PlatterLocation, Spin);
	DiscMesh->SetRelativeRotation(Spin);

	//톤암 메시는 거치대에서 +Y를 향하므로 X축으로 돌리면 바늘 쪽이 들림
	const FQuat Lift(FVector::XAxisVector, FMath::DegreesToRadians(ArmLift * ArmLiftAngle));
	const FQuat Yaw(FVector::ZAxisVector, FMath::DegreesToRadians(ArmYaw));
	ArmMesh->SetRelativeLocationAndRotation(Machine.ArmLocation, Yaw * Lift);
}

void ARecordStation::SetDiscShadowMoving(bool bMoving)
{
	const EShadowCacheInvalidationBehavior Behavior = bMoving ? EShadowCacheInvalidationBehavior::Auto : EShadowCacheInvalidationBehavior::Static;

	if (DiscMesh->ShadowCacheInvalidationBehavior != Behavior)
	{
		DiscMesh->ShadowCacheInvalidationBehavior = Behavior;
		DiscMesh->MarkRenderStateDirty();
	}
}
