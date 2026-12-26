//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordShelfComponent.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/Record/RecordStation.h"
#include "Data/RecordDefinition.h"
#include "Engine/CollisionProfile.h"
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

	if (!Interactor || !ScreenClass || !Station || !Station->IsOpened())
	{
		return false;
	}

	//다른 물건을 들고 있으면 판을 들 손이 없음
	return !Interactor->GetCarryComponent()->IsCarrying() || FindHeldRecord(Interactor);
}

FText URecordShelfComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return FindHeldRecord(Interactor) ? LOCTEXT("Change", "레코드 바꾸거나 다시 꽂기") : LOCTEXT("Select", "레코드 고르기");
}

float URecordShelfComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return 0.f;
}

void URecordShelfComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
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

const URecordDefinition* URecordShelfComponent::FindHeldRecord(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelMaterialItem* Item = FindHeldItem(Interactor);
	return Item ? Cast<URecordDefinition>(Item->GetMaterial()) : nullptr;
}

bool URecordShelfComponent::CanSelect(const URecordDefinition& Record) const
{
	const ARecordStation* Station = GetStation();
	return Station && Station->GetTotalStock(Record) > 0 && Station->FindLoadedMaterial() != &Record;
}

void URecordShelfComponent::HoldRecord(AStreamPlayerCharacter* Interactor, const URecordDefinition* Record) const
{
	ARecordStation* Station = GetStation();

	if (!Interactor || !Station || FindHeldRecord(Interactor) == Record)
	{
		return;
	}

	if (AChannelMaterialItem* Held = FindHeldItem(Interactor))
	{
		//꺼낸 판도 재고에 포함되어 있으므로 물체만 제거
		Station->RestoreJacket(*Held->GetMaterial());
		Held->Destroy();
	}

	if (Record)
	{
		//한 장뿐이라 내려놓은 판을 잃어버리면 다시 얻을 수 없음
		Station->ReturnTakenMaterial(*Record);
	}

	AChannelMaterialItem* Item = Record ? Station->TakeOutMaterial(*Record, GetComponentTransform()) : nullptr;

	if (Item && !Interactor->GetCarryComponent()->PickUp(Item))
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
	return Item && Item->GetStation() == GetStation() ? Item : nullptr;
}

#undef LOCTEXT_NAMESPACE
