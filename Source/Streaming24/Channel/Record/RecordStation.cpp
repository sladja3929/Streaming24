//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordStation.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/DecorSlotComponent.h"
#include "Channel/MaterialRefillComponent.h"
#include "Channel/Record/RecordBehavior.h"
#include "Channel/Record/RecordItem.h"
#include "Channel/Record/RecordMusicComponent.h"
#include "Channel/Record/RecordShelfComponent.h"
#include "Channel/Record/RecordStandComponent.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ChannelDefinition.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Texture2D.h"
#include "Interaction/StreamAction.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "Progress/ChannelState.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "UObject/ConstructorHelpers.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordStation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordStation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

static TAutoConsoleVariable<float> CVarRecordGaugeOverride(TEXT("Stream.Record.GaugeOverride"), -1.f, TEXT("턴테이블이 보여 주는 남은 재생 시간 강제 (0~1, -1이면 실제 게이지). 화면만 바뀌고 게이지는 그대로"), ECVF_Cheat);
static TAutoConsoleVariable<int32> CVarRecordGenreOverride(TEXT("Stream.Record.GenreOverride"), 0, TEXT("턴테이블에 보이는 장르 강제 (채널 재료 순서대로 1부터, 0이면 실제 상태). 화면만 바뀌고 시청자 배율은 그대로"), ECVF_Cheat);
static TAutoConsoleVariable<int32> CVarRecordMachineOverride(TEXT("Stream.Record.MachineOverride"), 0, TEXT("보이는 기계 단계 강제 (1부터, 0이면 구매 기록대로). 화면과 받침대의 조준 상자만 바뀌고 재생 시간과 자리 수는 그대로"), ECVF_Cheat);

namespace
{
	constexpr int32 LabelMaterialIndex = 1;

	//톤암과 목표의 차이가 이보다 크면 바늘을 들고 옮김
	constexpr float ArmFollowTolerance = 2.f;

	//바늘을 내린 채 홈을 따라가는 속도(초당 각도). 배속에서도 튀지 않고 따라감
	constexpr float ArmTrackSpeed = 2.f;

	//판 한 장의 두께. 판의 피벗은 밑면이라 두께 가운데를 축으로 돌려야 플래터에 그대로 놓임
	constexpr float DiscThickness = 0.22f;

	//이보다 멀면 판의 먼지가 보이지 않으므로 그리지 않음. 방송 카메라에서 판까지보다는 길어야 함
	constexpr float DustDrawDistance = 600.f;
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

	static ConstructorHelpers::FObjectFinder<UTexture2D> White(TEXT("/Engine/EngineResources/WhiteSquareTexture"));
	FullMask = White.Object;
	DiscMesh->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;

	ArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmMesh"));
	ArmMesh->SetupAttachment(DeckRoot);
	ArmMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	const auto MakeFlipperPart = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		return Part;
	};

	LiftMesh = MakeFlipperPart(TEXT("LiftMesh"), DeckRoot);
	RingMesh = MakeFlipperPart(TEXT("RingMesh"), LiftMesh);
	GripMesh = MakeFlipperPart(TEXT("GripMesh"), RingMesh);
	OppositeGripMesh = MakeFlipperPart(TEXT("OppositeGripMesh"), RingMesh);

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

	StandPick = CreateDefaultSubobject<URecordStandComponent>(TEXT("StandPick"));
	StandPick->SetupAttachment(StandMesh);
	StandPick->SetRelativeLocation(FVector(0., 2., 17.));
	StandPick->SetBoxExtent(FVector(17., 8., 17.));

	Music = CreateDefaultSubobject<URecordMusicComponent>(TEXT("Music"));
	Music->SetupAttachment(SceneRoot);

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
	JacketMesh->SetRelativeTransform(GetJacketTransform(0, 0.f));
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

	LiftMesh->SetStaticMesh(Machine.Flipper.LiftMesh);
	RingMesh->SetStaticMesh(Machine.Flipper.RingMesh);
	GripMesh->SetStaticMesh(Machine.Flipper.GripMesh);
	OppositeGripMesh->SetStaticMesh(Machine.Flipper.GripMesh);
	TubesMesh->SetStaticMesh(Machine.TubesMesh);
	GlassMesh->SetStaticMesh(Machine.GlassMesh);
	Machine.Light.ApplyTo(*MachineLight);
	BuildStand();

	//불빛이 없는 기계의 작은 표시등은 늘 같은 밝기
	BodyMesh->SetCustomPrimitiveDataFloat(FAccentLight::GlowDataIndex, 1.f);

	//바뀐 기계에서 지금 상태에 바로 맞춤
	bStarted = false;
	DEBUG_LOG(TEXT("기계 단계 %d 적용"), NewIndex + 1);
}

void ARecordStation::BuildStand()
{
	const FRecordMachine& Machine = GetMachine();
	const int32 Count = Machine.JacketSlots.Num();

	if (Machine.StandMesh)
	{
		StandMesh->SetStaticMesh(Machine.StandMesh);
	}

	if (ShownJackets.IsEmpty())
	{
		ShownJackets.AddDefaulted_GetRef().Mesh = JacketMesh;
	}

	while (ShownJackets.Num() < Count)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetStaticMesh(JacketMesh->GetStaticMesh());
		Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Mesh->SetupAttachment(StandMesh);
		Mesh->RegisterComponent();
		ShownJackets.AddDefaulted_GetRef().Mesh = Mesh;
	}

	//자리가 하나면 받침대 전체를 덮는 상자 하나로 충분
	const bool bPickEach = Count > 1;
	StandPick->SetCollisionEnabled(bPickEach ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);

	while (bPickEach && SlotPicks.Num() < Count)
	{
		URecordStandComponent* Pick = NewObject<URecordStandComponent>(this);
		Pick->SetSlot(SlotPicks.Num());
		Pick->SetupAttachment(StandMesh);
		Pick->RegisterComponent();
		SlotPicks.Add(Pick);
	}

	const UStaticMesh* Jacket = JacketMesh->GetStaticMesh();
	const FBox Bounds = Jacket ? Jacket->GetBoundingBox() : FBox(FVector::ZeroVector, FVector::ZeroVector);

	for (int32 Index = 0; Index < SlotPicks.Num(); ++Index)
	{
		const bool bUsed = bPickEach && Index < Count;
		SlotPicks[Index]->SetCollisionEnabled(bUsed ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);

		if (bUsed)
		{
			//뒤 재킷은 앞 재킷 위로 나온 만큼만 조준되도록 재킷에 꼭 맞춤
			const FTransform& Slot = Machine.JacketSlots[Index];
			SlotPicks[Index]->SetRelativeLocationAndRotation(Slot.TransformPosition(Bounds.GetCenter()), Slot.GetRotation());
			SlotPicks[Index]->SetBoxExtent(Bounds.GetExtent() + FVector(0., 0.3, 0.));
		}
	}
}

void ARecordStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!GetChannelState())
	{
		bStarted = false;
		DropArrivingDisc();
		Music->StopPlayback();
		return;
	}

	const int32 NewMachine = FindMachineIndex();

	if (NewMachine != MachineIndex)
	{
		ApplyMachine(NewMachine);

		if (CVarRecordMachineOverride.GetValueOnGameThread() <= 0 && FMath::Max(GetMachine().JacketSlots.Num(), 1) != GetSlotCount())
		{
			DEBUG_LOG(TEXT("%s: 기계 단계 %d의 재킷 자리(%d)와 산 상품의 자리 수(%d)가 다름"), *GetName(), NewMachine + 1, GetMachine().JacketSlots.Num(), GetSlotCount());
		}
	}

	if (!bStarted)
	{
		StartFromState();
	}

	UpdateSwap(DeltaSeconds);
	UpdateJackets(DeltaSeconds);
	UpdateMachine(DeltaSeconds);
	UpdateDust();
	UpdateArrivingDisc();
	UpdateShelf();
	UpdateMusic();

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
	//차례를 기다리는 판은 아직 플래터에 올리지 않음
	if (FindLoadedMaterial() != &Material)
	{
		return;
	}

	bSwapRequested = true;

	//트는 중에 갈면 톤암이 돌아가고 플래터가 멈춘 뒤에야 판을 만지므로, 그만큼 첫 곡도 늦춤
	//게이지가 1분 단위로 줄어 곡이 일찍 시작할 수 있으므로 여유를 더함
	constexpr float Margin = 0.5f;
	const float StopSeconds = GetStopSeconds();
	FindState()->Record.ExtraLeadSeconds = StopSeconds > 0.f ? StopSeconds + Margin : 0.f;
}

bool ARecordStation::UseMaterialItem(AChannelMaterialItem& Item)
{
	//올리고 나면 물체가 제거되므로 보이는 면을 먼저 기억
	const ARecordItem* Record = Cast<ARecordItem>(&Item);
	const bool bBackSide = Record && Record->IsBackSide();
	const UChannelMaterialDefinition* Material = Item.GetMaterial();

	if (!Super::UseMaterialItem(Item))
	{
		return false;
	}

	GetRecordBehavior().SetBackSide(*FindState(), Material->MaterialId, bBackSide);
	return true;
}

void ARecordStation::PutInPlace(AChannelMaterialItem& Item)
{
	ARecordItem* Record = Cast<ARecordItem>(&Item);

	//차례를 기다리는 판은 기계 안으로 들어가면 끝
	const bool bLoaded = Record && FindLoadedMaterial() == Item.GetMaterial();

	if (bLoaded)
	{
		DropArrivingDisc();
		ArrivingDisc = Record;
	}

	Item.LeaveHand(GetDiscAwayPose(Record && Record->IsBackSide()), bLoaded);
}

bool ARecordStation::IsMaterialPlaced(const UChannelMaterialDefinition& Material) const
{
	const FChannelState* State = GetChannelState();
	return State && URecordBehavior::FindDiscSlot(State->Record, Material.MaterialId) != INDEX_NONE;
}

ERecordDiscStatus ARecordStation::GetDiscStatus(const UChannelMaterialDefinition& Material) const
{
	const FChannelState* State = GetChannelState();
	const int32 Slot = State ? URecordBehavior::FindDiscSlot(State->Record, Material.MaterialId) : INDEX_NONE;

	if (Slot == INDEX_NONE)
	{
		return ERecordDiscStatus::None;
	}

	if (URecordBehavior::IsPlaySlot(State->Record, Slot))
	{
		return FindPlayingRecord() ? ERecordDiscStatus::Playing : ERecordDiscStatus::Finished;
	}

	return State->Record.Slots[Slot].bPlayed ? ERecordDiscStatus::Finished : ERecordDiscStatus::Waiting;
}

FText ARecordStation::GetBareHandPrompt() const
{
	const FChannelState* State = GetChannelState();
	const URecordDefinition* Record = FindSlotDisc(FindBareHandSlot());

	if (!Record)
	{
		return FText::GetEmpty();
	}

	return State->Record.bSkipping ? NSLOCTEXT("RecordStation", "FixSkip", "바늘 옮기기") : FText::Format(NSLOCTEXT("RecordStation", "TakeOff", "{0} 꺼내기"), Record->DisplayName);
}

float ARecordStation::GetBareHandHoldTime() const
{
	const FChannelState* State = GetChannelState();
	return State && State->Record.bSkipping ? StreamInteraction::Press : StreamInteraction::Confirm;
}

FName ARecordStation::GetBareHandSubject() const
{
	const URecordDefinition* Record = FindSlotDisc(FindBareHandSlot());
	return Record ? Record->MaterialId : FName();
}

FName ARecordStation::GetBareHandAction() const
{
	const FChannelState* State = GetChannelState();
	return State && State->Record.bSkipping ? StreamAction::FixSkip : StreamAction::TakeOffRecord;
}

void ARecordStation::InteractBareHand(AStreamPlayerCharacter& Interactor)
{
	FChannelState* State = FindState();

	if (!State)
	{
		return;
	}

	if (GetRecordBehavior().FixSkip(MakeContext(), *State))
	{
		//바늘을 들었다 놓는 모습
		ArmLift = 1.f;
		RecordAction(StreamAction::FixSkip);
		return;
	}

	TakeOffRecord(Interactor, FindBareHandSlot());
}

int32 ARecordStation::FindBareHandSlot() const
{
	const FChannelState* State = GetChannelState();

	if (!State)
	{
		return INDEX_NONE;
	}

	//규칙은 연출보다 먼저 다음 판으로 넘어가므로 보이는 판부터 찾음
	const int32 Shown = ShownRecord ? URecordBehavior::FindDiscSlot(State->Record, ShownRecord->MaterialId) : INDEX_NONE;

	if (Shown != INDEX_NONE)
	{
		return Shown;
	}

	return State->Record.bEmpty ? INDEX_NONE : State->Record.PlaySlot;
}

void ARecordStation::TakeOffRecord(AStreamPlayerCharacter& Interactor, int32 Slot)
{
	FChannelState* State = FindState();
	const URecordDefinition* Record = FindSlotDisc(Slot);

	if (!Record || !Record->ItemClass || Interactor.GetCarryComponent()->IsCarrying())
	{
		return;
	}

	//규칙의 면과 판은 연출보다 먼저 바뀌므로, 보이는 판을 집으면 보이는 면 그대로 듦
	const FRecordDeckState& Deck = State->Record;
	const bool bShown = Record == ShownRecord;
	const bool bBackSide = bShown ? IsBackSideUp() : URecordBehavior::IsPlaySlot(Deck, Slot) ? Deck.bBackSide : Deck.Slots[Slot].bBackSide;

	if (!GetRecordBehavior().TakeOffRecord(MakeContext(), *State, Slot))
	{
		return;
	}

	RecordAction(StreamAction::TakeOffRecord);

	//오던 판은 그 판이 있는 자리에서, 플래터의 판은 플래터에서, 기계 안에서 기다리던 판은 들어간 자리에서 꺼냄
	const ARecordItem* Arriving = ArrivingDisc.Get();
	const bool bArriving = Arriving && Arriving->GetMaterial() == Record;
	AChannelMaterialItem* Item = TakeOutMaterial(*Record, bArriving ? Arriving->GetDiscTransform() : bShown ? DiscMesh->GetComponentTransform() : GetDiscAwayPose(bBackSide));

	if (bArriving)
	{
		DropArrivingDisc();
	}

	if (ARecordItem* RecordItem = Cast<ARecordItem>(Item))
	{
		RecordItem->SetBackSide(bBackSide);
	}

	//들지 못한 판은 책장에 꽂힌 것으로 봄
	if (Item && !Interactor.GetCarryComponent()->PickUp(Item))
	{
		Item->Destroy();
		CoverRecord(*Record);
	}

	RefreshBroadcastState();

	//플래터에 다른 판이 보이는 동안에는 그 판을 치우는 연출을 이어 감
	if (!bShown)
	{
		return;
	}

	//판은 이미 손에 있으므로 치우는 연출 없이 비움
	ApplyRecord(nullptr);
	bSwapRequested = false;
	SwapAlpha = 0.f;

	//뒤집던 중이면 장치는 빈 채로 마저 움직여 제자리로 돌아감
	if (SwapPhase != ERecordSwapPhase::Flip)
	{
		SwapPhase = ERecordSwapPhase::None;
		SetDiscShadowMoving(false);
	}

	PlaceSwapMeshes();
}

bool ARecordStation::IsJacketOnStand(const UChannelMaterialDefinition& Material) const
{
	const FChannelState* State = GetChannelState();
	return State && URecordBehavior::FindJacketSlot(State->Record, Material.MaterialId) != INDEX_NONE;
}

FTransform ARecordStation::GetJacketPose(const UChannelMaterialDefinition& Material) const
{
	const FChannelState* State = GetChannelState();
	const int32 Slot = State ? URecordBehavior::FindJacketSlot(State->Record, Material.MaterialId) : INDEX_NONE;
	return GetJacketTransform(FMath::Max(Slot, 0), 0.f) * StandMesh->GetComponentTransform();
}

FTransform ARecordStation::GetShelfPose(const UChannelMaterialDefinition& Material) const
{
	const int32 Index = Definition->Materials.IndexOfByKey(&Material);
	const UInstancedStaticMeshComponent* Jackets = ShelfJackets.IsValidIndex(Index) ? ShelfJackets[Index].Get() : nullptr;
	return Jackets ? GetShelfJacketTransform(0) * Jackets->GetComponentTransform() : ShelfPick->GetComponentTransform();
}

int32 ARecordStation::GetSlotCount() const
{
	return GetChannelState() ? URecordBehavior::GetSlotCount(MakeContext()) : 1;
}

int32 ARecordStation::FindJacketTarget(int32 AimedSlot) const
{
	const FChannelState* State = GetChannelState();
	return State ? GetRecordBehavior().FindJacketTarget(MakeContext(), *State, AimedSlot) : 0;
}

const URecordDefinition* ARecordStation::FindSlotJacket(int32 Slot) const
{
	const FChannelState* State = GetChannelState();
	return State && State->Record.Slots.IsValidIndex(Slot) ? URecordBehavior::FindRecord(*Definition, State->Record.Slots[Slot].JacketId) : nullptr;
}

const URecordDefinition* ARecordStation::FindSlotDisc(int32 Slot) const
{
	const FChannelState* State = GetChannelState();
	return State && State->Record.Slots.IsValidIndex(Slot) ? URecordBehavior::FindRecord(*Definition, State->Record.Slots[Slot].DiscId) : nullptr;
}

void ARecordStation::PlaceJacket(ARecordItem& Item, int32 AimedSlot)
{
	if (FChannelState* State = FindState())
	{
		const int32 Slot = FindJacketTarget(AimedSlot);
		GetRecordBehavior().PlaceJacket(*State, Slot, Item.GetMaterial()->MaterialId);

		//손에서 옮겨 오는 모습은 Item이 맡음
		if (ShownJackets.IsValidIndex(Slot))
		{
			ShownJackets[Slot].Incoming = Cast<URecordDefinition>(Item.GetMaterial());
			ShownJackets[Slot].Carrier = &Item;
		}
	}
}

void ARecordStation::CoverRecord(const UChannelMaterialDefinition& Material)
{
	if (FChannelState* State = FindState())
	{
		GetRecordBehavior().TakeJacket(*State, Material.MaterialId);

		//손의 판이 이 자리부터 재킷을 옮겨 가므로 받침대의 재킷은 치우는 연출 없이 뺌
		for (int32 Slot = 0; Slot < ShownJackets.Num(); ++Slot)
		{
			FShownJacket& Jacket = ShownJackets[Slot];
			const URecordDefinition* Wanted = FindWantedJacket(Slot);

			if (Jacket.Record == &Material && Wanted != Jacket.Record)
			{
				Jacket.Alpha = 0.f;
				ApplyJacket(Jacket, Wanted);
				Jacket.Mesh->SetRelativeTransform(GetJacketTransform(Slot, 0.f));
			}
		}
	}
}

bool ARecordStation::CanTakeOutRecord() const
{
	const FChannelState* State = GetChannelState();
	return State && URecordBehavior::CanTakeOutRecord(MakeContext(), *State, GetTakenCount());
}

float ARecordStation::GetDust(const UChannelMaterialDefinition& Material, bool bBackSide) const
{
	const FChannelState* State = GetChannelState();
	return State ? State->Record.Dust.FindRef(Material.MaterialId).Get(bBackSide) : 0.f;
}

void ARecordStation::SetDust(const UChannelMaterialDefinition& Material, bool bBackSide, float Dust)
{
	if (FChannelState* State = FindState())
	{
		State->Record.Dust.FindOrAdd(Material.MaterialId).Get(bBackSide) = FMath::Clamp(Dust, 0.f, 1.f);
	}
}

const URecordBehavior& ARecordStation::GetRecordBehavior() const
{
	const URecordBehavior* Behavior = Cast<URecordBehavior>(&Definition->GetBehavior());
	return Behavior ? *Behavior : *GetDefault<URecordBehavior>();
}

#if !UE_BUILD_SHIPPING
void ARecordStation::DebugToggleSkip()
{
	FChannelState* State = FindState();

	if (State && !GetRecordBehavior().FixSkip(MakeContext(), *State))
	{
		GetRecordBehavior().StartSkip(MakeContext(), *State);
	}
}

void ARecordStation::DebugSetDust(float Dust)
{
	for (const UChannelMaterialDefinition* Material : Definition->Materials)
	{
		if (Material && GetTotalStock(*Material) > 0)
		{
			SetDust(*Material, false, Dust);
			SetDust(*Material, true, Dust);
		}
	}
}

void ARecordStation::DebugTurnOver()
{
	const UChannelMaterialDefinition* Loaded = FindLoadedMaterial();
	FChannelState* State = FindState();

	if (!State || !Loaded)
	{
		return;
	}

	GetRecordBehavior().FixSkip(MakeContext(), *State);
	State->Record.bBackSide = !State->Record.bBackSide;

	//기계가 뒤집은 것과 같은 상태로 만들어, 뒤집는 시간만큼 음악이 늦게 시작하게 함
	const FChannelModifiers& Modifiers = MakeContext().Modifiers;
	State->Record.bAutoFlipped = Modifiers.bAutoFlip;
	State->Record.ExtraLeadSeconds = Modifiers.SideChangeSeconds;
	State->Gauges[PlayGaugeIndex] = 1.f;
	RefreshBroadcastState();
}

void ARecordStation::DebugEndSide()
{
	FChannelState* State = FindState();

	if (State && FindPlayingRecord())
	{
		State->Gauges[PlayGaugeIndex] = UE_KINDA_SMALL_NUMBER;
	}
}
#endif

void ARecordStation::OnProgressLoaded()
{
	if (FChannelState* State = FindState())
	{
		GetRecordBehavior().ReturnAllJackets(*State);
	}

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

const URecordDefinition* ARecordStation::FindForcedRecord() const
{
	const int32 Override = CVarRecordGenreOverride.GetValueOnGameThread() - 1;
	return Definition->Materials.IsValidIndex(Override) ? Cast<URecordDefinition>(Definition->Materials[Override]) : nullptr;
}

const URecordDefinition* ARecordStation::FindWantedRecord() const
{
	const URecordDefinition* Forced = FindForcedRecord();
	return Forced ? Forced : URecordBehavior::FindLoadedRecord(*Definition, *GetChannelState());
}

const URecordDefinition* ARecordStation::FindWantedJacket(int32 Slot) const
{
	if (!GetMachine().JacketSlots.IsValidIndex(Slot))
	{
		return nullptr;
	}

	//강제한 판은 첫 자리에만 보여 줌
	const URecordDefinition* Forced = Slot == 0 ? FindForcedRecord() : nullptr;
	return Forced ? Forced : FindSlotJacket(Slot);
}

void ARecordStation::ApplyRecord(const URecordDefinition* Record)
{
	ShownRecord = Record;
	bShownBackSide = GetChannelState()->Record.bBackSide;
	DiscMesh->SetVisibility(Record != nullptr);

	if (Record)
	{
		DiscMesh->SetMaterial(LabelMaterialIndex, Record->LabelMaterial);
	}
}

void ARecordStation::UpdateDust()
{
	if (!ShownRecord)
	{
		return;
	}

	if (!DustInstance)
	{
		const ARecordItem* Item = ShownRecord->ItemClass ? Cast<ARecordItem>(ShownRecord->ItemClass->GetDefaultObject()) : nullptr;

		if (!Item || !Item->GetDustMaterial())
		{
			return;
		}

		//닦던 자리는 손에 든 동안만 따로 그리므로 여기서는 판 전체에 고르게 덮음
		DustInstance = UMaterialInstanceDynamic::Create(Item->GetDustMaterial(), this);
		DustInstance->SetTextureParameterValue(TEXT("DustMask"), FullMask);
		DiscMesh->SetOverlayMaterial(DustInstance);
		DiscMesh->SetOverlayMaterialMaxDrawDistance(DustDrawDistance);
	}

	DustInstance->SetScalarParameterValue(TEXT("Dust"), GetDust(*ShownRecord, IsBackSideUp()));
}

void ARecordStation::ApplyJacket(FShownJacket& Jacket, const URecordDefinition* Record)
{
	Jacket.Record = Record;
	Jacket.Mesh->SetVisibility(Record != nullptr);

	if (Record)
	{
		Jacket.Mesh->SetMaterial(0, Record->JacketMaterial);
	}
}

float ARecordStation::GetPlayYaw(float Gauge) const
{
	const FRecordMachine& Machine = GetMachine();

	//음악이 있으면 바늘이 곡과 함께 한 번만 안쪽까지 감
	const bool bHasMusic = ShownRecord && ShownRecord->GetMusicLength(bShownBackSide) > 0.f;
	const float Played = FMath::Frac((1.f - Gauge) * (bHasMusic ? 1 : Machine.RepeatCount));
	return FMath::Lerp(Machine.ArmStartYaw, Machine.ArmEndYaw, Played);
}

void ARecordStation::StartFromState()
{
	bStarted = true;
	bSwapRequested = false;
	SwapPhase = ERecordSwapPhase::None;
	SwapAlpha = 0.f;
	FlipTime = 0.f;
	SetDiscShadowMoving(false);
	DropArrivingDisc();
	ApplyRecord(FindWantedRecord());

	for (int32 Slot = 0; Slot < ShownJackets.Num(); ++Slot)
	{
		FShownJacket& Jacket = ShownJackets[Slot];
		Jacket.Alpha = 0.f;
		Jacket.Incoming = nullptr;
		ApplyJacket(Jacket, FindWantedJacket(Slot));
		Jacket.Mesh->SetRelativeTransform(GetJacketTransform(Slot, 0.f));
	}

	const float Gauge = GetPlayGauge();
	const bool bPlaying = Gauge > 0.f && ShownRecord;
	SpinSpeed = bPlaying ? SpinDegreesPerSecond : 0.f;
	ArmYaw = bPlaying ? GetPlayYaw(Gauge) : 0.f;
	ArmLift = 0.f;
	PlaceSwapMeshes();
	PlaceMachineParts();
}

bool ARecordStation::ShouldFlip() const
{
	return !bSwapRequested && ShownRecord && GetMachine().Flipper.RingMesh && FindWantedRecord() == ShownRecord && GetChannelState()->Record.bBackSide != bShownBackSide;
}

float ARecordStation::GetStopSeconds() const
{
	//판을 만지는 동안에는 톤암과 플래터가 이미 멈춰 있음
	switch (SwapPhase)
	{
	case ERecordSwapPhase::PutOn:
		return SwapAlpha * SwapTime;
	case ERecordSwapPhase::Flip:
		return FMath::Max(GetMachine().Flipper.GetTotalTime() - FlipTime, 0.f);
	case ERecordSwapPhase::TakeOff:
		return 0.f;
	case ERecordSwapPhase::None:
		break;
	}

	const float SpinDownTime = SpinSpeed / FMath::Max(SpinDegreesPerSecond, 1.f) * SpinUpTime;

	if (ArmYaw <= 0.f)
	{
		return FMath::Max(ArmLift * ArmLiftTime, SpinDownTime);
	}

	//톤암을 들어 거치대로 옮긴 뒤, 내리는 동안 플래터도 함께 멈춤
	return (1.f - ArmLift) * ArmLiftTime + ArmYaw / ArmSwingSpeed + FMath::Max(ArmLiftTime, SpinDownTime);
}

void ARecordStation::UpdateSwap(float DeltaSeconds)
{
	const URecordDefinition* Wanted = FindWantedRecord();

	//면만 바뀌었고 기계가 뒤집을 수 있으면 그 자리에서 뒤집고, 그 밖에는 판을 치우고 새로 올림
	const bool bFlip = ShouldFlip();
	bSwapRequested |= Wanted != ShownRecord || (Wanted && GetChannelState()->Record.bBackSide != bShownBackSide && !bFlip);

	switch (SwapPhase)
	{
	case ERecordSwapPhase::None:

		//톤암이 거치대로 돌아간 뒤에 판을 만짐
		if ((!bSwapRequested && !bFlip) || ArmYaw > 0.f || ArmLift > 0.f)
		{
			return;
		}

		//판을 만지려면 플래터도 멈춰야 함
		if (SpinSpeed > 0.f)
		{
			return;
		}

		if (!bSwapRequested)
		{
			SwapPhase = ERecordSwapPhase::Flip;
			FlipTime = 0.f;
			SetDiscShadowMoving(true);
			break;
		}

		//빈 플래터에는 치울 판이 없으므로 바로 새 판을 올림
		SwapPhase = ERecordSwapPhase::TakeOff;
		SwapAlpha = ShownRecord ? 0.f : 1.f;
		SetDiscShadowMoving(true);
		break;
	case ERecordSwapPhase::TakeOff:
		SwapAlpha = FMath::Min(SwapAlpha + DeltaSeconds / SwapTime, 1.f);

		if (SwapAlpha >= 1.f)
		{
			bSwapRequested = false;
			ApplyRecord(Wanted);
			SwapPhase = ERecordSwapPhase::PutOn;

			//손에서 온 판은 기다리던 각도 그대로 이어지게 맞춤
			if (ArrivingDisc.IsValid())
			{
				DiscAngle = -SpinAngle;
			}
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
	case ERecordSwapPhase::Flip:
		FlipTime += DeltaSeconds;

		if (FlipTime >= GetMachine().Flipper.GetTotalTime())
		{
			SwapPhase = ERecordSwapPhase::None;
			FlipTime = 0.f;
			bShownBackSide = !bShownBackSide;

			//뒤집힌 판은 도는 방향이 반대로 보이므로, 내려놓은 각도 그대로 이어지게 맞춤
			DiscAngle = FMath::Fmod(-2.f * SpinAngle - DiscAngle, 360.f);
			SetDiscShadowMoving(false);
		}

		break;
	}

	PlaceSwapMeshes();
}

void ARecordStation::UpdateJackets(float DeltaSeconds)
{
	for (int32 Slot = 0; Slot < ShownJackets.Num(); ++Slot)
	{
		FShownJacket& Jacket = ShownJackets[Slot];
		const URecordDefinition* Wanted = FindWantedJacket(Slot);
		const bool bChanging = Wanted != Jacket.Record;

		if (UpdateIncoming(Slot, DeltaSeconds))
		{
			continue;
		}

		if (!bChanging && Jacket.Alpha <= 0.f)
		{
			continue;
		}

		Jacket.Alpha = FMath::FInterpConstantTo(Jacket.Alpha, bChanging ? 1.f : 0.f, DeltaSeconds, 1.f / SwapTime);

		//세워 둔 재킷이 없으면 치우는 연출 없이 바로 새 재킷을 가져옴
		if (bChanging && (Jacket.Alpha >= 1.f || !Jacket.Record))
		{
			Jacket.Alpha = 1.f;
			ApplyJacket(Jacket, Wanted);
		}

		Jacket.Mesh->SetRelativeTransform(GetJacketTransform(Slot, Jacket.Alpha));
	}
}

bool ARecordStation::UpdateIncoming(int32 Slot, float DeltaSeconds)
{
	FShownJacket& Jacket = ShownJackets[Slot];

	//오는 사이에 도로 씌웠으면 맞을 재킷이 없음
	if (!Jacket.Incoming || FindWantedJacket(Slot) != Jacket.Incoming)
	{
		Jacket.Incoming = nullptr;
		return false;
	}

	const ARecordItem* Carrier = Jacket.Carrier.Get();

	if (Carrier && Carrier->IsJacketOnWay())
	{
		//먼저 있던 재킷은 새 재킷이 닿기 전에 비켜 줌
		Jacket.Alpha = Jacket.Record ? FMath::FInterpConstantTo(Jacket.Alpha, 1.f, DeltaSeconds, 1.f / Carrier->GetJacketTime()) : 0.f;
	}
	else
	{
		Jacket.Alpha = 0.f;
		ApplyJacket(Jacket, Jacket.Incoming);
		Jacket.Incoming = nullptr;
	}

	Jacket.Mesh->SetRelativeTransform(GetJacketTransform(Slot, Jacket.Alpha));
	return true;
}

FTransform ARecordStation::GetJacketTransform(int32 Slot, float Alpha) const
{
	const FRecordMachine& Machine = GetMachine();

	//겹친 재킷은 먼저 위로 다 뺀 뒤에 옮김
	const float PullEnd = Machine.JacketPull.IsNearlyZero() ? 0.f : 0.4f;
	const float Move = FMath::GetRangePct(PullEnd, 1.f, FMath::Max(Alpha, PullEnd));
	FTransform Transform = Machine.JacketSlots.IsValidIndex(Slot) ? Machine.JacketSlots[Slot] : FTransform::Identity;
	Transform.AddToTranslation(Machine.JacketPull * FMath::SmoothStep(0.f, FMath::Max(PullEnd, UE_KINDA_SMALL_NUMBER), Alpha));
	Transform.AddToTranslation(JacketSwapOffset * FMath::InterpEaseIn(0.f, 1.f, Move, 2.f));
	return Transform;
}

void ARecordStation::UpdateMusic()
{
	const FChannelState& State = *GetChannelState();
	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	const UBroadcastSimSubsystem* Broadcast = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();

	//자는 동안에는 시간이 빠르게 흘러 소리를 맞출 수 없음
	if (Broadcast->IsAsleep())
	{
		Music->StopPlayback(SleepFadeTime);
		return;
	}

	FRecordPlayback Playback;

	//바꾸는 연출이 끝나 바늘이 내려간 뒤에 소리가 나야 함
	if (SwapPhase == ERecordSwapPhase::None && !bSwapRequested && !ShouldFlip())
	{
		Playback.Record = FindPlayingRecord();
	}

	if (Playback.Record)
	{
		Playback.bBackSide = State.Record.bBackSide;
		Playback.Seconds = GetRecordBehavior().GetMusicSeconds(*Playback.Record, State.Record, State.Gauges[PlayGaugeIndex]);
		Playback.bSkipping = State.Record.bSkipping;
		Playback.bPaused = Clock->IsClockPaused();
		Playback.ClockSpeed = Clock->GetTimeScale();
	}

	Music->UpdatePlayback(Playback);
}

void ARecordStation::UpdateMachine(float DeltaSeconds)
{
	const float Gauge = GetPlayGauge();
	const bool bPlaying = Gauge > 0.f && ShownRecord && SwapPhase == ERecordSwapPhase::None && !bSwapRequested && !ShouldFlip();
	const float SpinTarget = bPlaying ? SpinDegreesPerSecond : 0.f;

	//멈출 때는 바늘을 먼저 들고, 틀 때는 제 속도가 된 뒤에 바늘을 옮김. 멈추는 순서를 바꾸면 GetStopSeconds도 함께 고침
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

		//재킷이 받침대에 있으면 꽂힌 재킷은 없음
		const UChannelMaterialDefinition& Material = *Definition->Materials[Index];
		const int32 Stock = FMath::Clamp(GetDisplayedStock(Material) - (IsJacketOnStand(Material) ? 1 : 0), 0, MaxJacketsPerSlot);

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

void ARecordStation::UpdateArrivingDisc()
{
	ARecordItem* Item = ArrivingDisc.Get();

	if (!Item)
	{
		DropArrivingDisc();
		return;
	}

	const bool bPutting = SwapPhase == ERecordSwapPhase::PutOn && ShownRecord == Item->GetMaterial();

	//닿았거나, 그사이 기계가 다른 판으로 넘어갔으면 끝
	if ((bPutting && Item->HasArrived()) || (SwapPhase == ERecordSwapPhase::None && !bSwapRequested))
	{
		DropArrivingDisc();
		return;
	}

	//판을 올리기 시작하면 내려가는 DiscMesh를 따라가 겹쳐지고, 그때까지는 이쪽만 보임
	Item->SetLeaveTarget(bPutting ? DiscMesh->GetComponentTransform() : GetDiscAwayPose(Item->IsBackSide()));

	if (bPutting)
	{
		DiscMesh->SetVisibility(false);
	}
}

void ARecordStation::DropArrivingDisc()
{
	if (ArrivingDisc.IsExplicitlyNull())
	{
		return;
	}

	if (ARecordItem* Item = ArrivingDisc.Get())
	{
		Item->Destroy();
	}

	//오던 판이 먼저 없어졌어도 숨겨 둔 판은 되돌림
	ArrivingDisc.Reset();
	DiscMesh->SetVisibility(ShownRecord != nullptr);
}

FTransform ARecordStation::GetDiscAwayPose(bool bBackSide) const
{
	const FRecordMachine& Machine = GetMachine();
	const FQuat Side = bBackSide ? FQuat(FVector::XAxisVector, UE_PI) : FQuat::Identity;
	const FVector Center(0.f, 0.f, DiscThickness * 0.5f);
	const FVector Location = Machine.DiscLocation + GetDiscCarry(1.f) + Center - Side.RotateVector(Center);
	return FTransform(Machine.DiscAway.GetRotation() * Side, Location) * DeckRoot->GetComponentTransform();
}

float ARecordStation::GetDiscMove(float Alpha)
{
	return FMath::InterpEaseIn(0.f, 1.f, FMath::GetRangePct(0.25f, 1.f, FMath::Max(Alpha, 0.25f)), 2.f);
}

FVector ARecordStation::GetDiscCarry(float Alpha) const
{
	const FRecordMachine& Machine = GetMachine();

	//판은 축에서 빠진 뒤에 옮김
	return FVector(0.f, 0.f, Machine.DiscRise * FMath::SmoothStep(0.f, 0.35f, Alpha)) + Machine.DiscAway.GetLocation() * GetDiscMove(Alpha);
}

void ARecordStation::PlaceSwapMeshes()
{
	const FRecordMachine& Machine = GetMachine();

	//두께 가운데를 축으로 돌므로 피벗(밑면)의 자리가 함께 돎
	const FVector Center(0.f, 0.f, DiscThickness * 0.5f);
	const FVector Flip = FVector(0.f, 0.f, Machine.Flipper.Rise * GetFlipRise()) + Center - GetDiscTurn().RotateVector(Center);
	DiscMesh->SetRelativeLocation(Machine.DiscLocation + GetDiscCarry(SwapAlpha) + Flip);
}

float ARecordStation::GetFlipRise() const
{
	const FRecordFlipper& Flipper = GetMachine().Flipper;
	const float TurnEnd = Flipper.GripTime + Flipper.RiseTime + Flipper.TurnTime;
	return FMath::SmoothStep(Flipper.GripTime, Flipper.GripTime + Flipper.RiseTime, FlipTime) - FMath::SmoothStep(TurnEnd, TurnEnd + Flipper.RiseTime, FlipTime);
}

FQuat ARecordStation::GetFlipTurn() const
{
	const FRecordFlipper& Flipper = GetMachine().Flipper;
	const float TurnStart = Flipper.GripTime + Flipper.RiseTime;
	return FRotator(0.f, 0.f, 180.f * FMath::SmoothStep(TurnStart, TurnStart + Flipper.TurnTime, FlipTime)).Quaternion();
}

FQuat ARecordStation::GetDiscTurn() const
{
	return GetFlipTurn() * GetSideTurn();
}

FQuat ARecordStation::GetSideTurn() const
{
	return bShownBackSide ? FQuat(FVector::XAxisVector, UE_PI) : FQuat::Identity;
}

bool ARecordStation::IsBackSideUp() const
{
	//반 바퀴의 절반을 넘기면 반대 면이 위를 향함
	return bShownBackSide != (GetFlipTurn().GetAxisZ().Z < 0.);
}

void ARecordStation::PlaceFlipper()
{
	const FRecordFlipper& Flipper = GetMachine().Flipper;

	if (!Flipper.RingMesh)
	{
		return;
	}

	LiftMesh->SetRelativeLocation(Flipper.Axis + FVector(0.f, 0.f, Flipper.Rise * GetFlipRise()));
	RingMesh->SetRelativeRotation(GetFlipTurn());

	const float Total = Flipper.GetTotalTime();
	const float Closed = FMath::SmoothStep(0.f, Flipper.GripTime, FlipTime) - FMath::SmoothStep(Total - Flipper.GripTime, Total, FlipTime);
	const FVector Open(Flipper.GripStroke * (1.f - Closed), 0.f, 0.f);
	GripMesh->SetRelativeLocation(Open);
	OppositeGripMesh->SetRelativeLocationAndRotation(-Open, FRotator(0.f, 180.f, 0.f));
}

void ARecordStation::PlaceMachineParts()
{
	const FRecordMachine& Machine = GetMachine();
	DeckRoot->SetRelativeTransform(Machine.Deck);

	const FQuat Spin(FVector::ZAxisVector, FMath::DegreesToRadians(SpinAngle));
	PlatterMesh->SetRelativeLocationAndRotation(Machine.PlatterLocation, Spin);

	const FQuat DiscSpin = GetFlipTurn() * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(SpinAngle + DiscAngle)) * GetSideTurn();
	DiscMesh->SetRelativeRotation(FQuat::Slerp(DiscSpin, Machine.DiscAway.GetRotation() * DiscSpin, GetDiscMove(SwapAlpha)));

	//톤암 메시는 거치대에서 +Y를 향하므로 X축으로 돌리면 바늘 쪽이 들림
	const FQuat Lift(FVector::XAxisVector, FMath::DegreesToRadians(ArmLift * ArmLiftAngle));
	const FQuat Yaw(FVector::ZAxisVector, FMath::DegreesToRadians(ArmYaw));
	ArmMesh->SetRelativeLocationAndRotation(Machine.ArmLocation, Yaw * Lift);
	PlaceFlipper();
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
