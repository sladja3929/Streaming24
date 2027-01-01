// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/StreamBed.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Interaction/StreamAction.h"
#include "Player/StreamPlayerCharacter.h"
#include "Sleep/SleepSubsystem.h"
#include "UI/GameTimeText.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamBed, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamBed, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

AStreamBed::AStreamBed()
{
	PrimaryActorTick.bCanEverTick = false;

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	SetRootComponent(InteractionBox);
	InteractionBox->SetBoxExtent(FVector(100.f, 60.f, 30.f));
	//조준 판정에만 반응하고 이동은 막지 않음
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool AStreamBed::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const USleepSubsystem* Sleep = GetWorld()->GetSubsystem<USleepSubsystem>();
	return Sleep && Sleep->GetState() == ESleepState::Awake;
}

FText AStreamBed::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return SleepPrompt;
}

FText AStreamBed::GetInteractionStatus_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	const USleepSubsystem* Sleep = GetWorld()->GetSubsystem<USleepSubsystem>();
	return Sleep ? FText::Format(WakeStatus, GameTimeText::Clock(Sleep->GetExpectedWakeMinutes())) : FText::GetEmpty();
}

float AStreamBed::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	//잠들면 되돌릴 수 없으므로 잘못 누르지 않게 함
	return StreamInteraction::Confirm;
}

FName AStreamBed::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return StreamAction::Sleep;
}

void AStreamBed::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (USleepSubsystem* Sleep = GetWorld()->GetSubsystem<USleepSubsystem>())
	{
		Sleep->StartSleep();
	}
}
