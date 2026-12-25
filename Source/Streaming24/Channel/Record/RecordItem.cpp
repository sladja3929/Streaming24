//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordItem.h"
#include "Components/StaticMeshComponent.h"
#include "Data/RecordDefinition.h"
#include "Materials/MaterialInterface.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordItem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordItem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

ARecordItem::ARecordItem()
{
	//재킷 앞면(메시 +Y)이 플레이어 쪽으로 비스듬히 보이는 각도
	HeldRotation = FRotator(0.f, 135.f, 0.f);
	PutDownYaw = 90.f;
}

void ARecordItem::InitializeMaterial(AChannelStation& InStation, const UChannelMaterialDefinition& InMaterial)
{
	Super::InitializeMaterial(InStation, InMaterial);

	if (const URecordDefinition* Record = Cast<URecordDefinition>(&InMaterial))
	{
		Mesh->SetMaterial(0, Record->JacketMaterial);
	}
}
