// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/ChannelStation.h"
#include "Algo/Count.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelBehavior.h"
#include "Channel/DecorSlotComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "Interaction/StreamAction.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"
#include "TimerManager.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelStation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelStation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//공용 방송 카메라의 부품 자리(cm). 모델을 다시 만들면 ArtSource/Export/BroadcastCamera_kit.json의 값으로 맞춤
	//카메라 기준 기울기 축. 머리의 원점
	const FVector CameraTiltAxis(-23.2, 0., -10.2);
	//머리 원점에서 기둥 위 끝까지
	constexpr double CameraPoleTop = -6.6;
	//바닥에서 기둥 아래 끝까지
	constexpr double CameraPoleBase = 2.;
	//기둥 메시의 길이
	constexpr double CameraPoleLength = 100.;
	//바닥에서 머리 원점까지의 최소 높이. 더 낮으면 머리와 받침이 겹침
	constexpr double CameraMinHead = 14.9;

	//카메라 기준 LIVE 표시등의 가운데. 빛 번짐과 조명의 자리
	const FVector CameraSignCenter(-25.1, 0., 22.7);
	//빛 번짐의 반지름
	constexpr float CameraGlowRadius = 19.f;

	//M_CamTally와 M_CamLive가 읽는 Custom Primitive Data 칸. 1 켜짐, 0 꺼짐(화면 위의 LIVE 등은 사라짐)
	constexpr int32 CameraTallyDataIndex = 0;

	//방송 상태를 바꾸는 곳이 여럿이라 짧은 간격으로 확인
	constexpr float CameraTallyInterval = 0.2f;
}

AChannelStation::AChannelStation()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	BroadcastCamera = CreateDefaultSubobject<UBroadcastCameraComponent>(TEXT("BroadcastCamera"));
	BroadcastCamera->SetupAttachment(SceneRoot);
	BroadcastCamera->CanCharacterStepUpOn = ECB_No;

	CameraTallyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CameraTallyMesh"));
	CameraTallyMesh->SetupAttachment(BroadcastCamera);
	CameraTallyMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	CameraTallyMesh->SetCastShadow(false);

	CameraTallyGlow = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("CameraTallyGlow"));
	CameraTallyGlow->SetupAttachment(BroadcastCamera);
	CameraTallyGlow->SetRelativeLocation(CameraSignCenter);
	CameraTallyGlow->SetVisibility(false);

	//닿는 거리가 짧고 그림자·간접광·안개를 쓰지 않아 낮음 단계에서도 그대로 켬
	CameraTallyLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CameraTallyLight"));
	CameraTallyLight->SetupAttachment(BroadcastCamera);
	CameraTallyLight->SetRelativeLocation(CameraSignCenter);
	CameraTallyLight->bUseInverseSquaredFalloff = false;
	CameraTallyLight->LightFalloffExponent = 3.f;
	CameraTallyLight->Intensity = 3.f;
	CameraTallyLight->LightColor = FColor(255, 0, 0);
	CameraTallyLight->AttenuationRadius = 80.f;
	CameraTallyLight->SourceRadius = 4.f;
	CameraTallyLight->IndirectLightingIntensity = 0.f;
	CameraTallyLight->VolumetricScatteringIntensity = 0.f;
	CameraTallyLight->CastShadows = false;
	CameraTallyLight->MaxDrawDistance = 1500.f;
	CameraTallyLight->MaxDistanceFadeRange = 300.f;
	CameraTallyLight->SetVisibility(false);

	const auto MakeCameraPart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(SceneRoot);
		Part->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);

		//상호작용 조준은 카메라 본체만 받음
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Part->CanCharacterStepUpOn = ECB_No;
		return Part;
	};

	CameraHeadMesh = MakeCameraPart(TEXT("CameraHeadMesh"));
	CameraPoleMesh = MakeCameraPart(TEXT("CameraPoleMesh"));
	CameraStandMesh = MakeCameraPart(TEXT("CameraStandMesh"));

	//발목 높이의 다리에 걸리지 않도록 몸은 기둥만 막음
	CameraStandMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

#if WITH_EDITORONLY_DATA
	//멀리 있어도 방송이 계속되어야 하므로 항상 로드
	bIsSpatiallyLoaded = false;
#endif
}

void AChannelStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	PlaceCameraParts();
}

void AChannelStation::BeginPlay()
{
	Super::BeginPlay();
	PlaceCameraParts();

	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();
	bRegistered = Progress && Simulation && Simulation->RegisterStation(this);

	RefreshShown();
	CheckDecorSlots();

	//공용 카메라를 쓰지 않는 채널(망원경)은 메시를 비워 둠
	if (CameraTallyMesh->GetStaticMesh())
	{
		if (CameraGlowMaterial)
		{
			CameraTallyGlow->AddElement(CameraGlowMaterial, nullptr, false, CameraGlowRadius, CameraGlowRadius, nullptr);
		}

		RefreshCameraTally();
		GetWorldTimerManager().SetTimer(CameraTallyTimer, this, &AChannelStation::RefreshCameraTally, CameraTallyInterval, true);
	}

	if (CameraStandMesh->GetStaticMesh() && CameraHeadMesh->GetRelativeLocation().Z - CameraFloorHeight < CameraMinHead)
	{
		DEBUG_LOG(TEXT("%s: 방송 카메라가 바닥에 너무 가까워 머리와 받침이 겹침"), *GetName());
	}
}

TArray<UPrimitiveComponent*, TInlineAllocator<5>> AChannelStation::GetCameraParts() const
{
	return { CameraTallyMesh, CameraTallyGlow, CameraHeadMesh, CameraPoleMesh, CameraStandMesh };
}

void AChannelStation::PlaceCameraParts()
{
	//받침은 기울어지지 않고 카메라의 좌우 방향만 따라감
	const FRotator Rotation = BroadcastCamera->GetRelativeRotation();
	const FRotator Yaw(0., Rotation.Yaw, 0.);
	const FVector Head = BroadcastCamera->GetRelativeLocation() + Rotation.RotateVector(CameraTiltAxis);
	const FVector PoleBase(Head.X, Head.Y, CameraFloorHeight + CameraPoleBase);
	const double PoleHeight = FMath::Max(Head.Z + CameraPoleTop - PoleBase.Z, 1.);

	CameraHeadMesh->SetRelativeLocationAndRotation(Head, Yaw);
	CameraPoleMesh->SetRelativeLocationAndRotation(PoleBase, Yaw);
	CameraPoleMesh->SetRelativeScale3D(FVector(1., 1., PoleHeight / CameraPoleLength));
	CameraStandMesh->SetRelativeLocationAndRotation(FVector(Head.X, Head.Y, CameraFloorHeight), Yaw);
}

void AChannelStation::RefreshCameraTally()
{
	//값이 같으면 엔진이 렌더 상태를 건드리지 않음
	const bool bOn = IsBroadcasting();
	CameraTallyMesh->SetCustomPrimitiveDataFloat(CameraTallyDataIndex, bOn ? 1.f : 0.f);
	CameraTallyGlow->SetVisibility(bOn);
	CameraTallyLight->SetVisibility(bOn);
}

bool AChannelStation::IsOpened() const
{
	return bRegistered && Progress->FindChannel(Definition->ChannelId);
}

void AChannelStation::RefreshShown()
{
	const bool bShown = CanOperate();
	SetActorHiddenInGame(!bShown);
	SetActorEnableCollision(bShown);
}

void AChannelStation::RefreshClipEvent()
{
	const FChannelState* State = FindState();
	const FActiveClipEvent Active = State ? State->ActiveClipEvent : FActiveClipEvent();

	if (Active.EventId == ShownClipEventId && Active.EndMinutes == ShownClipEndMinutes)
	{
		return;
	}

	DestroyClipActor();
	ShownClipEventId = Active.EventId;
	ShownClipEndMinutes = Active.EndMinutes;
	const FClipEventDefinition* Event = State ? ClipEvents::FindEvent(*Definition, Active.EventId) : nullptr;

	if (!Event)
	{
		return;
	}

	DEBUG_LOG(TEXT("%s 클립 이벤트 시작: %s"), *Definition->ChannelId.ToString(), *Event->EventId.ToString());

	if (Event->ActorClass)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ClipActor = GetWorld()->SpawnActor<AActor>(Event->ActorClass, Event->SpawnTransform * GetActorTransform(), Params);
	}
}

void AChannelStation::RestartClipEvent()
{
	DestroyClipActor();
	ShownClipEventId = NAME_None;
	ShownClipEndMinutes = 0;
	RefreshClipEvent();
}

void AChannelStation::DestroyClipActor()
{
	if (AActor* Actor = ClipActor.Get())
	{
		Actor->Destroy();
	}

	ClipActor.Reset();
}

bool AChannelStation::IsBroadcasting() const
{
	const FChannelState* State = FindState();
	return State && State->BroadcastState != EBroadcastState::Offline;
}

void AChannelStation::SetBroadcasting(bool bOn)
{
	FChannelState* State = FindState();

	if (!State || !IsOpened())
	{
		return;
	}

	const bool bWasOffline = State->BroadcastState == EBroadcastState::Offline;
	BroadcastSimulation::SetBroadcasting(Simulation->MakeContext(*Definition), *State, bOn);
	DEBUG_LOG(TEXT("%s 방송 상태: %s"), *Definition->ChannelId.ToString(), *UEnum::GetValueAsString(State->BroadcastState));

	if (bWasOffline && State->BroadcastState != EBroadcastState::Offline)
	{
		Simulation->OnBroadcastStarted.Broadcast(Definition->ChannelId);
	}
}

bool AChannelStation::Refill(int32 GaugeIndex, float Amount)
{
	FChannelState* State = FindState();

	if (!State)
	{
		return false;
	}

	const FChannelContext Context = Simulation->MakeContext(*Definition);

	if (!Definition->GetBehavior().Refill(Context, *State, GaugeIndex, Amount))
	{
		return false;
	}

	//다음 스텝을 기다리지 않고 방송 사고 해제
	BroadcastSimulation::RefreshBroadcastState(Context, *State);
	return true;
}

int32 AChannelStation::GetTotalStock(const UChannelMaterialDefinition& Material) const
{
	const FChannelState* State = GetChannelState();
	return State ? State->MaterialStock.FindRef(Material.MaterialId) : 0;
}

int32 AChannelStation::GetAvailableStock(const UChannelMaterialDefinition& Material) const
{
	int32 Available = GetTotalStock(Material);

	if (IsMaterialPlaced(Material))
	{
		--Available;
	}

	for (const TWeakObjectPtr<AChannelMaterialItem>& Item : TakenItems)
	{
		if (IsTaken(Item) && Item->GetMaterial() == &Material)
		{
			--Available;
		}
	}

	return FMath::Max(Available, 0);
}

int32 AChannelStation::GetDisplayedStock(const UChannelMaterialDefinition& Material) const
{
	const int32 Returning = Algo::CountIf(ReturningItems, [&Material](const TWeakObjectPtr<AChannelMaterialItem>& Item) { return Item.IsValid() && Item->GetMaterial() == &Material; });
	return FMath::Max(GetAvailableStock(Material) - Returning, 0);
}

bool AChannelStation::IsTaken(const TWeakObjectPtr<AChannelMaterialItem>& Item)
{
	return Item.IsValid() && !Item->IsLeaving();
}

int32 AChannelStation::GetTakenCount() const
{
	return Algo::CountIf(TakenItems, &AChannelStation::IsTaken);
}

const UChannelMaterialDefinition* AChannelStation::FindLoadedMaterial() const
{
	const FChannelState* State = GetChannelState();

	if (!State || State->LoadedMaterialId.IsNone())
	{
		return nullptr;
	}

	const TObjectPtr<UChannelMaterialDefinition>* Loaded = Definition->Materials.FindByPredicate([State](const UChannelMaterialDefinition* Material)
	{
		return Material && Material->bReusable && Material->MaterialId == State->LoadedMaterialId;
	});

	return Loaded ? *Loaded : nullptr;
}

bool AChannelStation::IsMaterialPlaced(const UChannelMaterialDefinition& Material) const
{
	return FindLoadedMaterial() == &Material;
}

AChannelMaterialItem* AChannelStation::TakeOutMaterial(const UChannelMaterialDefinition& Material, const FTransform& SpawnTransform)
{
	if (GetAvailableStock(Material) <= 0 || !Material.ItemClass)
	{
		return nullptr;
	}

	//보관함 메시의 스케일이 재료에 적용되지 않도록 위치와 회전만 사용
	const FTransform Transform(SpawnTransform.GetRotation(), SpawnTransform.GetLocation());
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AChannelMaterialItem* Item = GetWorld()->SpawnActor<AChannelMaterialItem>(Material.ItemClass, Transform, Params);

	if (Item)
	{
		Item->InitializeMaterial(*this, Material);
		TakenItems.RemoveAll([](const TWeakObjectPtr<AChannelMaterialItem>& Taken) { return !Taken.IsValid(); });
		TakenItems.Add(Item);
	}

	return Item;
}

bool AChannelStation::CanUseMaterial(const UChannelMaterialDefinition& Material) const
{
	const FChannelState* State = FindState();

	if (!State)
	{
		return false;
	}

	//판정과 실제 사용이 어긋나지 않도록 사본에 같은 규칙을 적용해 확인
	FChannelState Trial = *State;
	return Definition->GetBehavior().UseMaterial(Simulation->MakeContext(*Definition), Trial, Material);
}

void AChannelStation::CheckDecorSlots() const
{
	const UShopSubsystem* Shop = GetWorld()->GetSubsystem<UShopSubsystem>();

	if (!Shop || !Definition)
	{
		return;
	}

	const TInlineComponentArray<UDecorSlotComponent*> Slots(this);

	for (const UShopItemDefinition* Item : Shop->GetItems())
	{
		const UDecorShopItem* Decor = Cast<UDecorShopItem>(Item);

		if (!Decor || Decor->Channel != Definition)
		{
			continue;
		}

		if (!Slots.ContainsByPredicate([Decor](const UDecorSlotComponent* Slot) { return Slot->GetItemId() == Decor->ItemId; }))
		{
			DEBUG_LOG(TEXT("%s: 자리가 없어 사도 보이지 않는 꾸미기 %s"), *Definition->ChannelId.ToString(), *Decor->ItemId.ToString());
		}
	}
}

AChannelMaterialItem* AChannelStation::TakeOutStored(const UChannelMaterialDefinition& Material, const FTransform& From)
{
	const TWeakObjectPtr<AChannelMaterialItem>* Found = ReturningItems.FindByPredicate([&Material](const TWeakObjectPtr<AChannelMaterialItem>& Item) { return Item.IsValid() && Item->GetMaterial() == &Material; });
	AChannelMaterialItem* Returning = Found ? Found->Get() : nullptr;
	AChannelMaterialItem* Item = TakeOutMaterial(Material, Returning ? Returning->GetActorTransform() : From);

	if (Item && Returning)
	{
		Returning->Destroy();
	}

	return Item;
}

void AChannelStation::ReturnMaterialItem(AChannelMaterialItem& Item, const FTransform& To)
{
	ReturningItems.RemoveAll([](const TWeakObjectPtr<AChannelMaterialItem>& Returning) { return !Returning.IsValid(); });
	ReturningItems.Add(&Item);
	Item.LeaveHand(To);
}

bool AChannelStation::UseMaterialItem(AChannelMaterialItem& Item)
{
	if (!Item.GetMaterial() || !UseMaterial(*Item.GetMaterial()))
	{
		return false;
	}

	PutInPlace(Item);
	return true;
}

void AChannelStation::PutInPlace(AChannelMaterialItem& Item)
{
	Item.Destroy();
}

bool AChannelStation::UseMaterial(const UChannelMaterialDefinition& Material)
{
	FChannelState* State = FindState();
	int32* Stock = State ? State->MaterialStock.Find(Material.MaterialId) : nullptr;

	if (!Stock || *Stock <= 0)
	{
		return false;
	}

	const FChannelContext Context = Simulation->MakeContext(*Definition);

	if (!Definition->GetBehavior().UseMaterial(Context, *State, Material))
	{
		return false;
	}

	if (!Material.bReusable)
	{
		--*Stock;
	}

	BroadcastSimulation::RefreshBroadcastState(Context, *State);
	DEBUG_LOG(TEXT("%s 보충: %s, 남은 재고 %d"), *Definition->ChannelId.ToString(), *Material.MaterialId.ToString(), *Stock);
	RecordAction(StreamAction::UseMaterial);
	OnMaterialUsed(Material);
	return true;
}

void AChannelStation::RecordAction(FName Action)
{
	if (FChannelState* State = FindState())
	{
		++State->ActionCounts.FindOrAdd(Action);
	}
}

void AChannelStation::DiscardTakenMaterials()
{
	for (const TWeakObjectPtr<AChannelMaterialItem>& Item : TakenItems)
	{
		if (Item.IsValid())
		{
			Item->Destroy();
		}
	}

	TakenItems.Reset();
}

FChannelState* AChannelStation::FindState() const
{
	return bRegistered ? Progress->FindOpenOrClosedChannel(Definition->ChannelId) : nullptr;
}

FChannelContext AChannelStation::MakeContext() const
{
	return Simulation->MakeContext(*Definition);
}

void AChannelStation::RefreshBroadcastState() const
{
	if (FChannelState* State = FindState())
	{
		BroadcastSimulation::RefreshBroadcastState(MakeContext(), *State);
	}
}

void AChannelStation::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(CameraTallyTimer);
	DestroyClipActor();

	if (bRegistered)
	{
		Simulation->UnregisterStation(this);
		bRegistered = false;
	}

	Super::EndPlay(EndPlayReason);
}
