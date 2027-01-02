// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/BroadcastCameraComponent.h"
#include "Channel/ChannelStation.h"
#include "Engine/CollisionProfile.h"
#include "Interaction/StreamAction.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastCameraComponent, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastCameraComponent, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

UBroadcastCameraComponent::UBroadcastCameraComponent()
{
	SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
}

bool UBroadcastCameraComponent::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	return Station && Station->CanOperate();
}

FText UBroadcastCameraComponent::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	return Station && Station->IsBroadcasting() ? TurnOffPrompt : TurnOnPrompt;
}

FText UBroadcastCameraComponent::GetInteractionBlockReason_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	return Station && Station->IsOpened() ? FText::GetEmpty() : NSLOCTEXT("BroadcastCamera", "NotOpened", "PC에서 먼저 채널을 개설해 주세요");
}

float UBroadcastCameraComponent::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	//끄면 시청자가 0이 되므로 실수로 누르지 않게 함
	return Station && Station->IsBroadcasting() ? StreamInteraction::Confirm : StreamInteraction::Press;
}

FName UBroadcastCameraComponent::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const AChannelStation* Station = GetStation();
	return Station && Station->IsBroadcasting() ? StreamAction::BroadcastOff : StreamAction::BroadcastOn;
}

void UBroadcastCameraComponent::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (AChannelStation* Station = GetStation())
	{
		Station->SetBroadcasting(!Station->IsBroadcasting());
	}
}

AChannelStation* UBroadcastCameraComponent::GetStation() const
{
	return Cast<AChannelStation>(GetOwner());
}
