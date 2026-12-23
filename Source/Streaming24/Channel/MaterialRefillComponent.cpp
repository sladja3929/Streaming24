// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/MaterialRefillComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/CollisionProfile.h"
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
	return GetUsableItem(Interactor) != nullptr;
}

FText UMaterialRefillComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelMaterialItem* Item = GetUsableItem(Interactor);

	if (!Item)
	{
		return FText::GetEmpty();
	}

	const bool bCanUse = GetStation()->CanUseMaterial(*Item->GetMaterial());
	return FText::Format(bCanUse ? NSLOCTEXT("MaterialRefill", "Refill", "{0} 보충") : NSLOCTEXT("MaterialRefill", "NotNeeded", "아직 {0} 보충이 필요 없음"), Item->GetMaterial()->DisplayName);
}

float UMaterialRefillComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelMaterialItem* Item = GetUsableItem(Interactor);
	return Item ? GetStation()->GetRefillHoldTime(*Item->GetMaterial()) : 0.f;
}

void UMaterialRefillComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (AChannelMaterialItem* Item = GetUsableItem(Interactor))
	{
		GetStation()->UseMaterialItem(*Item);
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
