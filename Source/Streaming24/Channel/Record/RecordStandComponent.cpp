//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordStandComponent.h"
#include "Channel/Record/RecordItem.h"
#include "Channel/Record/RecordStation.h"
#include "Data/RecordDefinition.h"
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

#define LOCTEXT_NAMESPACE "RecordStand"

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
	return FindJacketItem(Interactor) || FindTakeOutDisc(Interactor);
}

FText URecordStandComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordStation* Station = GetStation();

	if (const ARecordItem* Item = FindJacketItem(Interactor))
	{
		const URecordDefinition* Old = Station->GetSlotCount() > 1 ? Station->FindSlotJacket(Station->FindJacketTarget(Slot)) : nullptr;
		const FText& Name = Item->GetMaterial()->DisplayName;
		return Old ? FText::Format(LOCTEXT("ReplaceJacket", "{0} 재킷 세우기 ({1} 치움)"), Name, Old->DisplayName) : FText::Format(LOCTEXT("PlaceJacket", "{0} 재킷 세우기"), Name);
	}

	if (const URecordDefinition* Disc = FindTakeOutDisc(Interactor))
	{
		const ERecordDiscStatus Status = Station->GetDiscStatus(*Disc);
		const FText StatusText = Status == ERecordDiscStatus::Playing ? LOCTEXT("Playing", "트는 중") : Status == ERecordDiscStatus::Waiting ? LOCTEXT("Waiting", "기다리는 중") : LOCTEXT("Finished", "다 틀었음");
		return FText::Format(LOCTEXT("TakeOut", "{0} 꺼내기 ({1})"), Disc->DisplayName, StatusText);
	}

	return FText::GetEmpty();
}

float URecordStandComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return HoldTime;
}

void URecordStandComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (ARecordItem* Item = FindJacketItem(Interactor))
	{
		GetStation()->PlaceJacket(*Item, Slot);
	}
	else if (FindTakeOutDisc(Interactor))
	{
		GetStation()->TakeOffRecord(*Interactor, Slot, GetComponentTransform());
	}
}

const URecordDefinition* URecordStandComponent::FindTakeOutDisc(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordStation* Station = GetStation();
	return Station && Interactor && !Interactor->GetCarryComponent()->IsCarrying() && Station->GetSlotCount() > 1 ? Station->FindSlotDisc(Slot) : nullptr;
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

#undef LOCTEXT_NAMESPACE
