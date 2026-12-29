// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/CarryComponent.h"
#include "Components/SceneComponent.h"
#include "Interaction/StreamCarryableItem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogCarryComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogCarryComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UCarryComponent::UCarryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCarryComponent::SetCarryAnchor(USceneComponent* InAnchor)
{
	CarryAnchor = InAnchor;
}

bool UCarryComponent::IsCarrying() const
{
	return IsValid(CarriedItem);
}

AStreamCarryableItem* UCarryComponent::GetCarriedItem() const
{
	return IsCarrying() ? CarriedItem.Get() : nullptr;
}

bool UCarryComponent::PickUp(AStreamCarryableItem* Item)
{
	if (!IsValid(Item) || IsCarrying() || !CarryAnchor)
	{
		return false;
	}

	CarriedItem = Item;
	Item->OnDestroyed.AddDynamic(this, &UCarryComponent::HandleCarriedItemDestroyed);
	Item->SetActorEnableCollision(false);
	Item->OnLeftHand.BindUObject(this, &UCarryComponent::HandleItemLeftHand);
	Item->AttachToComponent(CarryAnchor, FAttachmentTransformRules::KeepWorldTransform);
	Item->OnPickedUp();

	DEBUG_LOG(TEXT("들기: %s"), *GetNameSafe(Item));
	OnCarriedItemChanged.Broadcast(Item);
	return true;
}

void UCarryComponent::HandleItemLeftHand()
{
	CarriedItem = nullptr;
	OnCarriedItemChanged.Broadcast(nullptr);
}

void UCarryComponent::HandleCarriedItemDestroyed(AActor* DestroyedActor)
{
	if (DestroyedActor == CarriedItem)
	{
		CarriedItem = nullptr;
		OnCarriedItemChanged.Broadcast(nullptr);
	}
}
