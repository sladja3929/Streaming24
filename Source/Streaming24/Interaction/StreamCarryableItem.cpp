// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/StreamCarryableItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"

AStreamCarryableItem::AStreamCarryableItem()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	//발밑이나 통로에 내려놓아도 플레이어가 끼지 않도록 Pawn 통과
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

bool AStreamCarryableItem::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return Interactor && !Interactor->GetCarryComponent()->IsCarrying();
}

FText AStreamCarryableItem::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return PickUpPrompt;
}

float AStreamCarryableItem::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return PickUpHoldTime;
}

void AStreamCarryableItem::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (Interactor)
	{
		Interactor->GetCarryComponent()->PickUp(this);
	}
}

FBox AStreamCarryableItem::GetScaledLocalBounds() const
{
	const UStaticMesh* StaticMesh = Mesh->GetStaticMesh();

	if (!StaticMesh)
	{
		return FBox(FVector::ZeroVector, FVector::ZeroVector);
	}

	return StaticMesh->GetBoundingBox().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, GetActorScale3D()));
}
