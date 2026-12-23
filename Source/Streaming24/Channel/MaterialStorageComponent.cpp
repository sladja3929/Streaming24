// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/MaterialStorageComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelMaterialDefinition.h"
#include "Engine/CollisionProfile.h"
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

	if (!Interactor || !Material || !Station || !Station->IsOpened())
	{
		return false;
	}

	//재고가 없어도 이유를 프롬프트로 보여 주기 위해 대상에서 제외하지 않음
	return !Interactor->GetCarryComponent()->IsCarrying() || GetReturnableItem(Interactor);
}

FText UMaterialStorageComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();

	if (!Station || !Material)
	{
		return FText::GetEmpty();
	}

	const int32 Available = Station->GetAvailableStock(*Material);

	if (GetReturnableItem(Interactor))
	{
		return FText::Format(LOCTEXT("PutBack", "{0} 다시 넣기 (남은 수량 {1})"), Material->DisplayName, Available);
	}

	return FText::Format(Available > 0 ? LOCTEXT("TakeOut", "{0} 꺼내기 (남은 수량 {1})") : LOCTEXT("Empty", "{0} 없음 - PC에서 구매"), Material->DisplayName, Available);
}

float UMaterialStorageComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return TakeOutHoldTime;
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
		//꺼낸 재료도 재고에 포함되어 있으므로 물체만 제거
		Item->Destroy();
		return;
	}

	AChannelMaterialItem* Item = Station->TakeOutMaterial(*Material, GetComponentTransform());

	if (Item && !Interactor->GetCarryComponent()->PickUp(Item))
	{
		Item->Destroy();
	}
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
