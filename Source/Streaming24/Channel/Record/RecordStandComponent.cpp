//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordStandComponent.h"
#include "Channel/Record/RecordItem.h"
#include "Channel/Record/RecordStation.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordStandComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordStandComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

URecordStandComponent::URecordStandComponent()
{
	//조준만 받고 플레이어는 막지 않음
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool URecordStandComponent::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return FindJacketItem(Interactor) != nullptr;
}

FText URecordStandComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordItem* Item = FindJacketItem(Interactor);
	return Item ? FText::Format(NSLOCTEXT("RecordStand", "PlaceJacket", "{0} 재킷 세우기"), Item->GetMaterial()->DisplayName) : FText::GetEmpty();
}

float URecordStandComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return HoldTime;
}

void URecordStandComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (ARecordItem* Item = FindJacketItem(Interactor))
	{
		GetStation()->PlaceJacket(*Item);
	}
}

ARecordStation* URecordStandComponent::GetStation() const
{
	return Cast<ARecordStation>(GetOwner());
}

ARecordItem* URecordStandComponent::FindJacketItem(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordStation* Station = GetStation();
	ARecordItem* Item = Interactor ? Cast<ARecordItem>(Interactor->GetCarryComponent()->GetCarriedItem()) : nullptr;
	return Station && Item && Item->GetMaterial() && Item->GetStation() == Station && !Station->IsJacketOnStand(*Item->GetMaterial()) ? Item : nullptr;
}
