// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/MaterialStorageComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelStation.h"
#include "Channel/StockDisplayComponent.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/StreamAction.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMaterialStorageComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMaterialStorageComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "MaterialStorage"

UMaterialStorageComponent::UMaterialStorageComponent()
{
	SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
}

bool UMaterialStorageComponent::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();

	if (!Interactor || !Material || !Station || !Station->CanOperate())
	{
		return false;
	}

	//재고가 없어도 이유를 프롬프트로 보여 주기 위해 대상에서 제외하지 않음
	return !Interactor->GetCarryComponent()->IsCarrying() || GetReturnableItem(Interactor);
}

FText UMaterialStorageComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (!Material)
	{
		return FText::GetEmpty();
	}

	return GetReturnableItem(Interactor) ? LOCTEXT("PutBack", "보관하기") : FText::Format(LOCTEXT("TakeOut", "{0} 꺼내기"), Material->DisplayName);
}

FText UMaterialStorageComponent::GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	return Station && Material ? Material->GetStockText(Station->GetAvailableStock(*Material)) : FText::GetEmpty();
}

FText UMaterialStorageComponent::GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();

	if (!Station || !Material || GetReturnableItem(Interactor) || Station->GetAvailableStock(*Material) > 0)
	{
		return FText::GetEmpty();
	}

	return FText::Format(LOCTEXT("Empty", "{0}|hpp(이,가) 없습니다"), Material->DisplayName);
}

float UMaterialStorageComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return StreamInteraction::Press;
}

FName UMaterialStorageComponent::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	if (GetReturnableItem(Interactor))
	{
		return StreamAction::PutBack;
	}

	return Material ? Material->GetTakeOutAction() : FName();
}

void UMaterialStorageComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	AChannelStation* Station = GetStation();

	if (!Station || !Material || !Interactor)
	{
		return;
	}

	if (AChannelMaterialItem* Item = GetReturnableItem(Interactor))
	{
		//꺼낸 재료도 재고에 포함되어 있으므로 물체만 돌려보냄
		Station->ReturnMaterialItem(*Item, GetStockTransform(0));
		return;
	}

	AChannelMaterialItem* Item = Station->TakeOutStored(*Material, GetStockTransform(-1));

	if (Item && !Interactor->GetCarryComponent()->PickUp(Item))
	{
		Item->Destroy();
	}
}

FTransform UMaterialStorageComponent::GetStockTransform(int32 Offset) const
{
	const TInlineComponentArray<UStockDisplayComponent*> Displays(GetOwner());
	UStockDisplayComponent* const* Display = Displays.FindByPredicate([this](const UStockDisplayComponent* Candidate) { return Candidate->GetMaterialDefinition() == Material; });
	return Display ? (*Display)->GetNextSlotTransform(Offset) : GetComponentTransform();
}

AChannelStation* UMaterialStorageComponent::GetStation() const
{
	return Cast<AChannelStation>(GetOwner());
}

AChannelMaterialItem* UMaterialStorageComponent::GetReturnableItem(const AStreamPlayerCharacter* Interactor) const
{
	AChannelMaterialItem* Item = Interactor ? Cast<AChannelMaterialItem>(Interactor->GetCarryComponent()->GetCarriedItem()) : nullptr;
	return Item && Item->GetStation() == GetStation() && Item->GetMaterial() == Material ? Item : nullptr;
}

#undef LOCTEXT_NAMESPACE
