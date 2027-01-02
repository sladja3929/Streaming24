//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordShelfComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/Record/RecordStation.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/StreamAction.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "UI/RecordSelectWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordShelfComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordShelfComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "RecordShelf"

URecordShelfComponent::URecordShelfComponent()
{
	//조준만 받고 플레이어는 막지 않음
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool URecordShelfComponent::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const ARecordStation* Station = GetStation();

	if (!Interactor || !ScreenClass || !Station || !Station->CanOperate())
	{
		return false;
	}

	//다른 물건을 들고 있으면 판을 들 손이 없음
	return !Interactor->GetCarryComponent()->IsCarrying() || FindHeldItem(Interactor);
}

FText URecordShelfComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return FindHeldItem(Interactor) ? LOCTEXT("PutBack", "보관하기") : LOCTEXT("Select", "레코드 고르기");
}

FText URecordShelfComponent::GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelMaterialItem* Held = FindHeldItem(Interactor);
	return Held && GetStation()->IsJacketOnStand(*Held->GetMaterial()) ? LOCTEXT("NeedJacket", "재킷을 씌워 주세요") : FText::GetEmpty();
}

float URecordShelfComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return StreamInteraction::Press;
}

FName URecordShelfComponent::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return FindHeldItem(Interactor) ? StreamAction::PutBack : StreamAction::SelectRecord;
}

void URecordShelfComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (AChannelMaterialItem* Held = FindHeldItem(Interactor))
	{
		//꺼낸 판도 재고에 포함되어 있으므로 물체만 돌려보냄
		if (!GetStation()->IsJacketOnStand(*Held->GetMaterial()))
		{
			GetStation()->ReturnMaterialItem(*Held, GetStation()->GetShelfPose(*Held->GetMaterial()));
		}

		return;
	}

	AStreamPlayerController* Controller = Interactor ? Interactor->GetController<AStreamPlayerController>() : nullptr;

	if (!Controller)
	{
		return;
	}

	if (URecordSelectWidget* Screen = Cast<URecordSelectWidget>(Controller->OpenScreen(ScreenClass)))
	{
		Screen->SetShelf(*this, *Interactor);
	}
}

bool URecordShelfComponent::CanSelect(const URecordDefinition& Record) const
{
	const ARecordStation* Station = GetStation();
	return Station && Station->CanTakeOutRecord() && Station->GetAvailableStock(Record) > 0 && !Station->IsMaterialPlaced(Record);
}

void URecordShelfComponent::TakeOutRecord(AStreamPlayerCharacter& Interactor, const URecordDefinition& Record) const
{
	if (Interactor.GetCarryComponent()->IsCarrying() || !CanSelect(Record))
	{
		return;
	}

	AChannelMaterialItem* Item = GetStation()->TakeOutStored(Record, GetStation()->GetShelfPose(Record));

	if (!Item)
	{
		return;
	}

	if (Interactor.GetCarryComponent()->PickUp(Item))
	{
		GetStation()->RecordAction(StreamAction::SelectRecord);
	}
	else
	{
		Item->Destroy();
	}
}

ARecordStation* URecordShelfComponent::GetStation() const
{
	return Cast<ARecordStation>(GetOwner());
}

AChannelMaterialItem* URecordShelfComponent::FindHeldItem(const AStreamPlayerCharacter* Interactor) const
{
	AChannelMaterialItem* Item = Interactor ? Cast<AChannelMaterialItem>(Interactor->GetCarryComponent()->GetCarriedItem()) : nullptr;
	return Item && Item->GetMaterial() && Item->GetStation() == GetStation() ? Item : nullptr;
}

#undef LOCTEXT_NAMESPACE
