// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/ChannelStation.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Broadcast/ClipEvents.h"
#include "Channel/BroadcastCameraComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelBehavior.h"
#include "Channel/DecorSlotComponent.h"
#include "Data/ChannelDefinition.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelStation, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelStation, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

AChannelStation::AChannelStation()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	BroadcastCamera = CreateDefaultSubobject<UBroadcastCameraComponent>(TEXT("BroadcastCamera"));
	BroadcastCamera->SetupAttachment(SceneRoot);

#if WITH_EDITORONLY_DATA
	//멀리 있어도 방송이 계속되어야 하므로 항상 로드
	bIsSpatiallyLoaded = false;
#endif
}

void AChannelStation::BeginPlay()
{
	Super::BeginPlay();

	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();
	bRegistered = Progress && Simulation && Simulation->RegisterStation(this);
	RefreshOpened();
	CheckDecorSlots();
}

bool AChannelStation::IsOpened() const
{
	return FindState() != nullptr;
}

void AChannelStation::RefreshOpened()
{
	const bool bOpened = IsOpened();
	SetActorHiddenInGame(!bOpened);
	SetActorEnableCollision(bOpened);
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

	if (!State)
	{
		return;
	}

	BroadcastSimulation::SetBroadcasting(Simulation->MakeContext(*Definition), *State, bOn);
	DEBUG_LOG(TEXT("%s 방송 상태: %s"), *Definition->ChannelId.ToString(), *UEnum::GetValueAsString(State->BroadcastState));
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
	const FChannelState* State = FindState();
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
		if (Item.IsValid() && Item->GetMaterial() == &Material)
		{
			--Available;
		}
	}

	return FMath::Max(Available, 0);
}

const UChannelMaterialDefinition* AChannelStation::FindLoadedMaterial() const
{
	const FChannelState* State = FindState();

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

float AChannelStation::GetRefillHoldTime(const UChannelMaterialDefinition& Material) const
{
	return IsOpened() ? Material.RefillHoldTime * Simulation->MakeContext(*Definition).Modifiers.RefillTimeMultiplier : Material.RefillHoldTime;
}

bool AChannelStation::UseMaterialItem(AChannelMaterialItem& Item)
{
	if (!Item.GetMaterial() || !UseMaterial(*Item.GetMaterial()))
	{
		return false;
	}

	Item.Destroy();
	return true;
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
	OnMaterialUsed(Material);
	return true;
}

void AChannelStation::ReturnTakenMaterial(const UChannelMaterialDefinition& Material)
{
	for (const TWeakObjectPtr<AChannelMaterialItem>& Item : TakenItems)
	{
		if (Item.IsValid() && Item->GetMaterial() == &Material)
		{
			Item->Destroy();
		}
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
	return bRegistered ? Progress->FindChannel(Definition->ChannelId) : nullptr;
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
	DestroyClipActor();

	if (bRegistered)
	{
		Simulation->UnregisterStation(this);
		bRegistered = false;
	}

	Super::EndPlay(EndPlayReason);
}
