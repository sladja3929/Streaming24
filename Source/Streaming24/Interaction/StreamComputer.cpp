// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/StreamComputer.h"
#include "Components/BoxComponent.h"
#include "Interaction/StreamAction.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "UI/StreamScreenWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamComputer, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamComputer, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

AStreamComputer::AStreamComputer()
{
	PrimaryActorTick.bCanEverTick = false;

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	SetRootComponent(InteractionBox);
	InteractionBox->SetBoxExtent(FVector(30.f, 35.f, 25.f));
	//조준 판정에만 반응하고 이동은 막지 않음
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

bool AStreamComputer::CanInteract_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return ScreenClass != nullptr;
}

FText AStreamComputer::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return UsePrompt;
}

float AStreamComputer::GetInteractionHoldTime_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return StreamInteraction::Press;
}

FName AStreamComputer::GetInteractionAction_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return StreamAction::UseComputer;
}

void AStreamComputer::Interact_Implementation(AStreamPlayerCharacter* Interactor)
{
	if (AStreamPlayerController* Controller = Interactor ? Interactor->GetController<AStreamPlayerController>() : nullptr)
	{
		Controller->OpenScreen(ScreenClass);
	}
}
