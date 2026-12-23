// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelMaterialDefinition.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelMaterialItem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelMaterialItem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void AChannelMaterialItem::InitializeMaterial(AChannelStation& InStation, const UChannelMaterialDefinition& InMaterial)
{
	Station = &InStation;
	Material = &InMaterial;
}

FText AChannelMaterialItem::GetInteractionPrompt_Implementation(const AStreamPlayerCharacter* Interactor) const
{
	return Material ? FText::Format(NSLOCTEXT("ChannelMaterialItem", "PickUp", "{0} 들기"), Material->DisplayName) : Super::GetInteractionPrompt_Implementation(Interactor);
}
