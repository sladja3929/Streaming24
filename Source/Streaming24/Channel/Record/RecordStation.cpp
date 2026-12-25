//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordStation.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/DecorSlotComponent.h"
#include "Channel/MaterialRefillComponent.h"
#include "Channel/Record/RecordBehavior.h"
#include "Channel/Record/RecordShelfComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Progress/ChannelState.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordStation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordStation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

static TAutoConsoleVariable<float> CVarRecordGaugeOverride(TEXT("Stream.Record.GaugeOverride"), -1.f, TEXT("턴테이블이 보여 주는 남은 재생 시간 강제 (0~1, -1이면 실제 게이지). 화면만 바뀌고 게이지는 그대로"), ECVF_Cheat);
static TAutoConsoleVariable<int32> CVarRecordGenreOverride(TEXT("Stream.Record.GenreOverride"), 0, TEXT("턴테이블에 보이는 장르 강제 (채널 재료 순서대로 1부터, 0이면 실제 상태). 화면만 바뀌고 시청자 배율은 그대로"), ECVF_Cheat);
static TAutoConsoleVariable<int32> CVarRecordMachineOverride(TEXT("Stream.Record.MachineOverride"), 0, TEXT("보이는 기계 단계 강제 (1부터, 0이면 구매 기록대로). 화면만 바뀌고 재생 시간은 그대로"), ECVF_Cheat);

namespace
{
	constexpr int32 LabelMaterialIndex = 1;

	//톤암과 목표의 차이가 이보다 크면 바늘을 들고 옮김
	constexpr float ArmFollowTolerance = 2.f;

	//바늘을 내린 채 홈을 따라가는 속도(초당 각도). 배속에서도 튀지 않고 따라감
	constexpr float ArmTrackSpeed = 2.f;

	//판 한 장의 두께. 쌓인 판 위에서는 바늘도 그만큼 높음
	constexpr float DiscThickness = 0.22f;

	//톤암 축에서 바늘까지의 거리
	constexpr float ArmReach = 22.f;
}

ARecordStation::ARecordStation()
{
	PrimaryActorTick.bCanEverTick = true;

	BodyMesh = CreateDefaultSubobject<UMaterialRefillComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(SceneRoot);

	DeckRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DeckRoot"));
	DeckRoot->SetupAttachment(BodyMesh);

	PlatterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatterMesh"));
	PlatterMesh->SetupAttachment(DeckRoot);
	PlatterMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	PlatterMesh->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;

	//옮길 때 플래터의 도는 각도를 따라가지 않도록 데크에 붙이고 각도만 함께 맞춤
	DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DiscMesh"));
	DiscMesh->SetupAttachment(DeckRoot);
	DiscMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	DiscMesh->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;

	ArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmMesh"));
	ArmMesh->SetupAttachment(DeckRoot);
	ArmMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	TubesMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubesMesh"));
	TubesMesh->SetupAttachment(BodyMesh);
	TubesMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	TubesMesh->SetCastShadow(false);

	GlassMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassMesh"));
	GlassMesh->SetupAttachment(BodyMesh);
	GlassMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	GlassMesh->SetCastShadow(false);

	MachineLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MachineLight"));
	MachineLight->SetupAttachment(BodyMesh);
	FAccentLight::InitLight(*MachineLight);

	//모델의 정면이 -Y라서 방 쪽을 보게 돌려 놓음
	const FRotator FaceRoom(0., 180., 0.);

	const auto MakeDecor = [this, &FaceRoom](const TCHAR* Name, const TCHAR* ItemId, const FVector& Location)
	{
		UDecorSlotComponent* Slot = CreateDefaultSubobject<UDecorSlotComponent>(Name);
		Slot->SetupAttachment(SceneRoot);
		Slot->SetRelativeLocationAndRotation(Location, FaceRoom);
		Slot->SetItemId(ItemId);
		return Slot;
	};

	PlantMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlantMesh"));
	PlantMesh->SetupAttachment(SceneRoot);
	PlantMesh->SetRelativeLocationAndRotation(FVector(65., 20., 0.), FaceRoom);
	PlantMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	//화분·재킷·기계(3단계까지)를 가리지 않는 자리
	CandleDecor = MakeDecor(TEXT("CandleDecor"), TEXT("RecordDecor_Candle"), FVector(42., -8., 0.));
	IncenseDecor = MakeDecor(TEXT("IncenseDecor"), TEXT("RecordDecor_Incense"), FVector(14., -12., 0.));
	CatMotherDecor = MakeDecor(TEXT("CatMotherDecor"), TEXT("RecordDecor_CatMother"), FVector(45., 61., 17.2));
	CatKittenDecor = MakeDecor(TEXT("CatKittenDecor"), TEXT("RecordDecor_CatKitten"), FVector(64., -10., 0.));
	SnowGlobeDecor = MakeDecor(TEXT("SnowGlobeDecor"), TEXT("RecordDecor_SnowGlobe"), FVector(-11., 61., 17.2));

	Machines.SetNum(1);

	StandMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StandMesh"));
	StandMesh->SetupAttachment(SceneRoot);
	StandMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	JacketMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JacketMesh"));
	JacketMesh->SetupAttachment(StandMesh);
	JacketMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	ShelfRackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShelfRackMesh"));
	ShelfRackMesh->SetupAttachment(SceneRoot);
	ShelfRackMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	//책장의 충돌 상자가 재킷 앞면보다 튀어나와 있어 그 앞까지 내밂
	ShelfPick = CreateDefaultSubobject<URecordShelfComponent>(TEXT("ShelfPick"));
	ShelfPick->SetupAttachment(ShelfRackMesh);
	ShelfPick->SetRelativeLocation(FVector(0., 1.6, 15.8));
	ShelfPick->SetBoxExtent(FVector(31., 15.7, 15.7));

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

	//BP에 저장된 옛 부착 부모(BodyMesh)가 생성자 값을 덮으므로 데크로 다시 붙임
	for (USceneComponent* Part : { PlatterMesh.Get(), DiscMesh.Get(), ArmMesh.Get() })
	{
		Part->AttachToComponent(DeckRoot, FAttachmentTransformRules::KeepRelativeTransform);
	}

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

const FRecordMachine& ARecordStation::GetMachine() const
{
	static const FRecordMachine DefaultMachine;

	//에디터에서 미리 볼 때는 아직 단계를 정하지 않아 첫 단계
	const int32 Index = FMath::Max(MachineIndex, 0);
	return Machines.IsValidIndex(Index) ? Machines[Index] : DefaultMachine;
}

int32 ARecordStation::FindMachineIndex() const
{
	const int32 Override = CVarRecordMachineOverride.GetValueOnGameThread();

	if (Override > 0)
	{
		return FMath::Min(Override, Machines.Num()) - 1;
	}

	const UStreamProgressSubsystem* Purchases = GetProgress();
	int32 Found = INDEX_NONE;

	for (int32 Index = 0; Index < Machines.Num(); ++Index)
	{
		const UShopItemDefinition* Item = Machines[Index].RequiredItem;

		if (!Item || (Purchases && Purchases->GetPurchaseCount(Item->ItemId) > 0))
		{
			Found = Index;
		}
	}

	return Found;
}

void ARecordStation::ApplyMachine(int32 NewIndex)
{
	MachineIndex = NewIndex;
	const FRecordMachine& Machine = GetMachine();

	if (Machine.BodyMesh)
	{
		BodyMesh->SetStaticMesh(Machine.BodyMesh);
		BodyMesh->SetRelativeLocation(Machine.Location);
		PlatterMesh->SetStaticMesh(Machine.PlatterMesh);
		ArmMesh->SetStaticMesh(Machine.ArmMesh);
	}

	TubesMesh->SetStaticMesh(Machine.TubesMesh);
	GlassMesh->SetStaticMesh(Machine.GlassMesh);
	Machine.Light.ApplyTo(*MachineLight);

	//불빛이 없는 기계의 작은 표시등은 늘 같은 밝기
	BodyMesh->SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, 1.f);

	for (UStaticMeshComponent* Disc : StackDiscs)
	{
		Disc->DestroyComponent();
	}

	StackDiscs.Reset();

	for (int32 Index = 0; Index < FMath::Min(Machine.WaitingDiscs.Num(), Machine.DiscCount - 1); ++Index)
	{
		UStaticMeshComponent* Disc = NewObject<UStaticMeshComponent>(this);
		Disc->SetStaticMesh(DiscMesh->GetStaticMesh());
		Disc->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Disc->SetupAttachment(DeckRoot);
		Disc->RegisterComponent();
		StackDiscs.Add(Disc);
	}

	//바뀐 기계에서 지금 상태에 바로 맞춤
	bStarted = false;
	DEBUG_LOG(TEXT("기계 단계 %d 적용"), NewIndex + 1);
}

void ARecordStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!GetChannelState())
	{
		bStarted = false;
		return;
	}

	const int32 NewMachine = FindMachineIndex();

	if (NewMachine != MachineIndex)
	{
		ApplyMachine(NewMachine);
	}

	if (!bStarted)
	{
		StartFromState();
	}

	UpdateSwap(DeltaSeconds);
	UpdateMachine(DeltaSeconds);
	UpdateShelf();

	const FAccentLight& Light = GetMachine().Light;

	if (Light.Intensity > 0.f)
	{
		LightTime += DeltaSeconds;
		const float Level = Light.GetLevel(GetWorld(), LightTime);
		MachineLight->SetIntensity(Light.Intensity * Level);
		BodyMesh->SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, Level);
		TubesMesh->SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, Level);
	}
}

void ARecordStation::OnMaterialUsed(const UChannelMaterialDefinition& Material)
{
	bSwapRequested = true;

	//같은 판을 다시 틀 때는 재킷을 그대로 둠
	bJacketRequested |= ShownRecord != &Material;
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

const URecordDefinition* ARecordStation::FindPlayingRecord() const
{
	const FChannelState* State = GetChannelState();

	if (!State || !State->Gauges.IsValidIndex(PlayGaugeIndex) || State->Gauges[PlayGaugeIndex] <= 0.f)
	{
		return nullptr;
	}

	return URecordBehavior::FindLoadedRecord(*Definition, *State);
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

	for (UStaticMeshComponent* Disc : StackDiscs)
	{
		Disc->SetVisibility(Record != nullptr);

		if (Record)
		{
			Disc->SetMaterial(LabelMaterialIndex, Record->LabelMaterial);
		}
	}
}

int32 ARecordStation::GetWantedDiscIndex(float Gauge) const
{
	const int32 Count = GetMachine().DiscCount;
	return FMath::Clamp(FMath::FloorToInt32((1.f - Gauge) * Count), 0, FMath::Max(Count - 1, 0));
}

float ARecordStation::GetPlayYaw(float Gauge) const
{
	const FRecordMachine& Machine = GetMachine();
	const float Played = FMath::Frac((1.f - Gauge) * Machine.DiscCount * Machine.RepeatCount);
	return FMath::Lerp(Machine.ArmStartYaw, Machine.ArmEndYaw, Played);
}

void ARecordStation::StartFromState()
{
	bStarted = true;
	bSwapRequested = false;
	bJacketRequested = false;
	bJacketMoves = false;
	SwapPhase = ERecordSwapPhase::None;
	SwapAlpha = 0.f;
	SetDiscShadowMoving(false);
	ApplyRecord(FindWantedRecord());

	const float Gauge = GetPlayGauge();
	DiscIndex = GetWantedDiscIndex(Gauge);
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
	bJacketRequested |= Wanted != ShownRecord;
	bSwapRequested |= Wanted != ShownRecord;

	//매달린 다음 판은 플래터가 도는 채로 떨어지고, 그 밖에는 판을 치우고 새로 올림
	const int32 WantedDisc = GetWantedDiscIndex(GetPlayGauge());
	const bool bDrop = WantedDisc > DiscIndex && StackDiscs.IsValidIndex(WantedDisc - 1) && !bSwapRequested;
	bSwapRequested |= ShownRecord && WantedDisc != DiscIndex && !bDrop;

	switch (SwapPhase)
	{
	case ERecordSwapPhase::None:

		//톤암이 거치대로 돌아간 뒤에 판을 만짐
		if ((!bSwapRequested && !bDrop) || ArmYaw > 0.f || ArmLift > 0.f)
		{
			return;
		}

		if (bDrop)
		{
			SwapPhase = ERecordSwapPhase::Drop;
			DiscIndex = WantedDisc;
			SwapAlpha = 1.f;
			SetDiscShadowMoving(true);
			break;
		}

		//판을 치우려면 플래터도 멈춰야 함
		if (SpinSpeed > 0.f)
		{
			return;
		}

		SwapPhase = ERecordSwapPhase::TakeOff;
		bJacketMoves = bJacketRequested;
		SetDiscShadowMoving(true);
		break;
	case ERecordSwapPhase::TakeOff:
		SwapAlpha = FMath::Min(SwapAlpha + DeltaSeconds / SwapTime, 1.f);

		if (SwapAlpha >= 1.f)
		{
			//판만 치우는 도중에 새 앨범이 들어왔으면 이번 판을 올린 뒤 재킷과 함께 다시 바꿈
			if (bJacketMoves || !bJacketRequested)
			{
				bSwapRequested = false;
				bJacketRequested = false;
				ApplyRecord(Wanted);
			}

			DiscIndex = WantedDisc;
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
	case ERecordSwapPhase::Drop:
		SwapAlpha = FMath::Max(SwapAlpha - DeltaSeconds / DropTime, 0.f);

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
	const bool bSpinning = Gauge > 0.f && ShownRecord && (SwapPhase == ERecordSwapPhase::None || SwapPhase == ERecordSwapPhase::Drop) && !bSwapRequested;

	//다음 판이 떨어질 차례면 바늘만 거치대로 돌아감
	const bool bPlaying = bSpinning && SwapPhase == ERecordSwapPhase::None && GetWantedDiscIndex(Gauge) == DiscIndex;
	const float SpinTarget = bSpinning ? SpinDegreesPerSecond : 0.f;

	//멈출 때는 바늘을 먼저 들고, 틀 때는 제 속도가 된 뒤에 바늘을 옮김
	const bool bArmOnRest = ArmYaw <= 0.f;

	if (bSpinning || bArmOnRest)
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

		for (int32 Order = 0; Order < Stock; ++Order)
		{
			Transforms.Add(GetShelfJacketTransform(Order));
		}

		Jackets->ClearInstances();
		Jackets->AddInstances(Transforms, false);
	}
}

FTransform ARecordStation::GetShelfJacketTransform(int32 Order) const
{
	const UStaticMesh* Mesh = JacketMesh->GetStaticMesh();
	const FVector Size = Mesh ? Mesh->GetBoundingBox().GetSize() : FVector::ZeroVector;
	const float Lean = FMath::DegreesToRadians(ShelfJacketLean);

	//첫 재킷의 위쪽 모서리가 왼쪽 철판에 닿고, 나머지는 그 옆에 나란히 기댐
	const float First = (ShelfPlateThickness - ShelfSlotPitch) * 0.5f + Size.Z * FMath::Sin(Lean) + Size.Y * 0.5f;
	FTransform Transform = JacketInSlot;
	Transform.SetRotation(FQuat(FVector::YAxisVector, -Lean) * Transform.GetRotation());
	Transform.AddToTranslation(FVector(First + Order * ShelfJacketGap / FMath::Cos(Lean), 0., 0.));
	return Transform;
}

float ARecordStation::GetDiscMove() const
{
	const bool bCarried = SwapPhase == ERecordSwapPhase::TakeOff || SwapPhase == ERecordSwapPhase::PutOn;
	return bCarried ? FMath::InterpEaseIn(0.f, 1.f, FMath::GetRangePct(0.25f, 1.f, FMath::Max(SwapAlpha, 0.25f)), 2.f) : 0.f;
}

void ARecordStation::PlaceSwapMeshes()
{
	const FRecordMachine& Machine = GetMachine();
	const bool bDropping = SwapPhase == ERecordSwapPhase::Drop;
	const float Carried = bDropping ? 0.f : SwapAlpha;

	//판은 축에서 빠진 뒤에, 재킷은 처음부터 부드럽게 출발
	const FVector Carry = FVector(0.f, 0.f, Machine.DiscRise * FMath::SmoothStep(0.f, 0.35f, Carried)) + Machine.DiscAway.GetLocation() * GetDiscMove();
	const auto GetStackLocation = [&Machine](int32 Index) { return Machine.DiscLocation + FVector(0.f, 0.f, DiscThickness * Index); };

	if (StackDiscs.IsEmpty())
	{
		DiscMesh->SetRelativeLocation(Machine.DiscLocation + Carry);
	}
	else
	{
		FVector Playing = GetStackLocation(DiscIndex);

		if (bDropping)
		{
			//떨어질수록 빨라짐
			Playing = FMath::Lerp(Machine.WaitingDiscs[DiscIndex - 1], Playing, FMath::Square(1.f - SwapAlpha));
		}

		DiscMesh->SetRelativeLocation(Playing + Carry);

		for (int32 Index = 0; Index < StackDiscs.Num(); ++Index)
		{
			const bool bPlayed = Index < DiscIndex;
			StackDiscs[Index]->SetRelativeLocation((bPlayed ? GetStackLocation(Index) : Machine.WaitingDiscs[Index]) + Carry);
		}
	}

	FTransform Jacket = JacketOnStand;

	//이어 트는 판은 같은 앨범이므로 판을 바꿔 끼워도 재킷은 그대로 둠
	if (bJacketMoves)
	{
		Jacket.AddToTranslation(JacketSwapOffset * FMath::InterpEaseIn(0.f, 1.f, Carried, 2.f));
	}

	JacketMesh->SetRelativeTransform(Jacket);
}

void ARecordStation::PlaceMachineParts()
{
	const FRecordMachine& Machine = GetMachine();
	DeckRoot->SetRelativeTransform(Machine.Deck);

	const FQuat Spin(FVector::ZAxisVector, FMath::DegreesToRadians(SpinAngle));
	PlatterMesh->SetRelativeLocationAndRotation(Machine.PlatterLocation, Spin);
	DiscMesh->SetRelativeRotation(FQuat::Slerp(Spin, Machine.DiscAway.GetRotation() * Spin, GetDiscMove()));

	//톤암 메시는 거치대에서 +Y를 향하므로 X축으로 돌리면 바늘 쪽이 들림
	//판이 쌓였으면 그 높이만큼 더 들리되, 거치대에서는 그대로 놓임
	const float StackTilt = StackDiscs.IsEmpty() ? 0.f : DiscThickness * DiscIndex / ArmReach * FMath::Clamp(ArmYaw / Machine.ArmStartYaw, 0.f, 1.f);
	const FQuat Lift(FVector::XAxisVector, FMath::DegreesToRadians(ArmLift * ArmLiftAngle) + StackTilt);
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
