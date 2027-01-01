//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordStandComponent.h"
#include "Channel/Record/RecordItem.h"
#include "Channel/Record/RecordStation.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/StreamAction.h"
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
	return FindJacketItem(Interactor) || FindBareItem(Interactor) || FindTakeOutDisc(Interactor);
}

FText URecordStandComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (FindJacketItem(Interactor))
	{
		return LOCTEXT("PlaceJacket", "재킷 세우기");
	}

	if (FindBareItem(Interactor))
	{
		return LOCTEXT("CoverRecord", "재킷 씌우기");
	}

	const URecordDefinition* Disc = FindTakeOutDisc(Interactor);
	return Disc ? FText::Format(LOCTEXT("TakeOut", "{0} 꺼내기"), Disc->DisplayName) : FText::GetEmpty();
}

FText URecordStandComponent::GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordStation* Station = GetStation();

	if (FindJacketItem(Interactor))
	{
		const URecordDefinition* Old = Station->GetSlotCount() > 1 ? Station->FindSlotJacket(Station->FindJacketTarget(Slot)) : nullptr;
		return Old ? FText::Format(LOCTEXT("ReplaceJacket", "{0} 재킷과 교체"), Old->DisplayName) : FText::GetEmpty();
	}

	const URecordDefinition* Disc = FindTakeOutDisc(Interactor);

	if (!Disc)
	{
		return FText::GetEmpty();
	}

	switch (Station->GetDiscStatus(*Disc))
	{
	case ERecordDiscStatus::Playing:
		return LOCTEXT("Playing", "트는 중");
	case ERecordDiscStatus::Waiting:
		return LOCTEXT("Waiting", "기다리는 중");
	default:
		return LOCTEXT("Finished", "다 틀었음");
	}
}

float URecordStandComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	//재킷은 다시 세우거나 씌울 수 있지만, 꺼낸 판은 처음부터 다시 틀어야 함
	return FindTakeOutDisc(Interactor) ? StreamInteraction::Confirm : StreamInteraction::Press;
}

FName URecordStandComponent::GetInteractionSubject_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const URecordDefinition* Disc = FindTakeOutDisc(Interactor);
	return Disc ? Disc->MaterialId : FName();
}

FName URecordStandComponent::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (FindJacketItem(Interactor))
	{
		return StreamAction::PlaceJacket;
	}

	return FindBareItem(Interactor) ? StreamAction::CoverRecord : StreamAction::TakeOffRecord;
}

void URecordStandComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (ARecordItem* Item = FindJacketItem(Interactor))
	{
		GetStation()->PlaceJacket(*Item, Slot);
		GetStation()->RecordAction(StreamAction::PlaceJacket);
	}
	else if (const ARecordItem* BareItem = FindBareItem(Interactor))
	{
		GetStation()->CoverRecord(*BareItem->GetMaterial());
		GetStation()->RecordAction(StreamAction::CoverRecord);
	}
	else if (FindTakeOutDisc(Interactor))
	{
		GetStation()->TakeOffRecord(*Interactor, Slot);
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
	ARecordItem* Item = FindHeldItem(Interactor);
	return Item && !GetStation()->IsJacketOnStand(*Item->GetMaterial()) ? Item : nullptr;
}

ARecordItem* URecordStandComponent::FindBareItem(const AStreamPlayerCharacter* Interactor) const
{
	ARecordItem* Item = FindHeldItem(Interactor);
	return Item && GetStation()->FindSlotJacket(Slot) == Item->GetMaterial() ? Item : nullptr;
}

ARecordItem* URecordStandComponent::FindHeldItem(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordStation* Station = GetStation();
	ARecordItem* Item = Interactor ? Cast<ARecordItem>(Interactor->GetCarryComponent()->GetCarriedItem()) : nullptr;
	return Station && Item && Item->GetMaterial() && Item->GetStation() == Station ? Item : nullptr;
}

#undef LOCTEXT_NAMESPACE
