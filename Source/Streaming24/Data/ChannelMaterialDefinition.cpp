// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/ChannelMaterialDefinition.h"
#include "Channel/ChannelMaterialItem.h"
#include "Interaction/StreamAction.h"
#include "Misc/DataValidation.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelMaterialDefinition, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelMaterialDefinition, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

FName UChannelMaterialDefinition::GetTakeOutAction() const
{
	return StreamAction::TakeOut;
}

FText UChannelMaterialDefinition::GetStockText(int32 Stock) const
{
	return MaxStock > 0 ? FText::Format(NSLOCTEXT("ChannelMaterial", "LimitedStock", "{0}/{1}개"), Stock, MaxStock) : FText::Format(NSLOCTEXT("ChannelMaterial", "Stock", "{0}개"), Stock);
}

#if WITH_EDITOR
EDataValidationResult UChannelMaterialDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (MaterialId.IsNone())
	{
		Context.AddError(FText::FromString(TEXT("MaterialId가 비어 있으면 재고를 저장할 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	if (!ItemClass)
	{
		Context.AddError(FText::FromString(TEXT("ItemClass가 없으면 보관함에서 꺼낼 수 없음")));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif
