// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/MaterialRefillComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/StreamAction.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMaterialRefillComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMaterialRefillComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UMaterialRefillComponent::UMaterialRefillComponent()
{
	SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
}

bool UMaterialRefillComponent::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	//지금 보충할 수 없어도 이유를 프롬프트로 보여 주기 위해 대상에서 제외하지 않음
	return GetUsableItem(Interactor) || CanUseBareHand(Interactor);
}

FText UMaterialRefillComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (const AChannelMaterialItem* Item = GetUsableItem(Interactor))
	{
		return Item->GetMaterial()->UsePrompt;
	}

	return CanUseBareHand(Interactor) ? GetStation()->GetBareHandPrompt() : FText::GetEmpty();
}

FText UMaterialRefillComponent::GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (const AChannelMaterialItem* Item = GetUsableItem(Interactor))
	{
		return GetStation()->CanUseMaterial(*Item->GetMaterial()) ? FText::GetEmpty() : Item->GetMaterial()->BlockReason;
	}

	return CanUseBareHand(Interactor) ? GetStation()->GetBareHandBlockReason() : FText::GetEmpty();
}

float UMaterialRefillComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return CanUseBareHand(Interactor) ? GetStation()->GetBareHandHoldTime() : StreamInteraction::Press;
}

FName UMaterialRefillComponent::GetInteractionSubject_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return CanUseBareHand(Interactor) ? GetStation()->GetBareHandSubject() : FName();
}

FName UMaterialRefillComponent::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (GetUsableItem(Interactor))
	{
		return StreamAction::UseMaterial;
	}

	return CanUseBareHand(Interactor) ? GetStation()->GetBareHandAction() : FName();
}

void UMaterialRefillComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (AChannelMaterialItem* Item = GetUsableItem(Interactor))
	{
		GetStation()->UseMaterialItem(*Item);
	}
	else if (CanUseBareHand(Interactor))
	{
		GetStation()->InteractBareHand(*Interactor);
	}
}

AChannelStation* UMaterialRefillComponent::GetStation() const
{
	return Cast<AChannelStation>(GetOwner());
}

AChannelMaterialItem* UMaterialRefillComponent::GetUsableItem(const AStreamPlayerCharacter* Interactor) const
{
	AChannelMaterialItem* Item = Interactor ? Cast<AChannelMaterialItem>(Interactor->GetCarryComponent()->GetCarriedItem()) : nullptr;
	return Item && Item->GetMaterial() && Item->GetStation() && Item->GetStation() == GetStation() ? Item : nullptr;
}

bool UMaterialRefillComponent::CanUseBareHand(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	return Station && Interactor && !Interactor->GetCarryComponent()->IsCarrying() && !Station->GetBareHandPrompt().IsEmpty();
}
