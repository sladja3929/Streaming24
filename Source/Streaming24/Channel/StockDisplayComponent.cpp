//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/StockDisplayComponent.h"
#include "Channel/ChannelStation.h"
#include "Engine/CollisionProfile.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStockDisplayComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStockDisplayComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UStockDisplayComponent::UStockDisplayComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	//꺼내고 넣는 것이 늦어 보이지 않는 간격
	PrimaryComponentTick.TickInterval = 0.05f;
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	//마당 밖 멀리서는 그리지 않음. r.ViewDistanceScale이 곱해져 낮음 단계는 48 m
	InstanceStartCullDistance = 12000;
	InstanceEndCullDistance = 12000;
}

void UStockDisplayComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AChannelStation* Station = Cast<AChannelStation>(GetOwner());
	const int32 Count = Station && Material ? FMath::Min(Station->GetDisplayedStock(*Material), Slots.Num()) : 0;

	while (GetInstanceCount() < Count)
	{
		AddInstance(Slots[GetInstanceCount()]);
	}

	while (GetInstanceCount() > Count)
	{
		RemoveInstance(GetInstanceCount() - 1);
	}
}

FTransform UStockDisplayComponent::GetNextSlotTransform(int32 Offset) const
{
	const int32 Index = FMath::Clamp(GetInstanceCount() + Offset, 0, FMath::Max(Slots.Num() - 1, 0));
	return Slots.IsValidIndex(Index) ? Slots[Index] * GetComponentTransform() : GetComponentTransform();
}
