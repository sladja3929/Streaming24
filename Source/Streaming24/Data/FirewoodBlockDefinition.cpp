//Fill out your copyright notice in the Description page of Project Settings.

#include "Data/FirewoodBlockDefinition.h"
#include "Data/FirewoodDefinition.h"
#include "Interaction/StreamAction.h"
#include "Misc/DataValidation.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogFirewoodBlockDefinition, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogFirewoodBlockDefinition, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

const FName UFirewoodBlockDefinition::ChopActionName = TEXT("ChopWood");

UFirewoodBlockDefinition::UFirewoodBlockDefinition()
{
	//채우는 양이 0이면 채널 규칙이 받아들이지 않아 불에 바로 넣을 수 없음
	RefillAmount = 0.f;
	InitialStock = 0;
	UsePrompt = NSLOCTEXT("FirewoodBlock", "Use", "절단목 넣기");
	BlockReason = NSLOCTEXT("FirewoodBlock", "ChopFirst", "그루터기에서 패 주세요");
}

FName UFirewoodBlockDefinition::GetTakeOutAction() const
{
	return StreamAction::TakeOutBlock;
}

bool UFirewoodBlockDefinition::HasRoomForPieces(const FChannelState& State) const
{
	return Firewood && Firewood->HasRoom(State.MaterialStock.FindRef(Firewood->MaterialId), PieceCount);
}

bool UFirewoodBlockDefinition::Finish(FChannelState& State) const
{
	int32* Blocks = State.MaterialStock.Find(MaterialId);

	if (!Firewood || !Blocks || *Blocks <= 0)
	{
		return false;
	}

	//쪼갬목을 추가하면 맵이 다시 할당되어 포인터가 무효가 될 수 있으므로 먼저 뺌
	--*Blocks;
	State.MaterialStock.FindOrAdd(Firewood->MaterialId) += PieceCount;
	++State.ActionCounts.FindOrAdd(ChopActionName);
	return true;
}

#if WITH_EDITOR
EDataValidationResult UFirewoodBlockDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!Firewood)
	{
		Context.AddError(FText::FromString(TEXT("Firewood가 없으면 패도 나오는 것이 없음")));
		Result = EDataValidationResult::Invalid;
	}

	if (RefillAmount > 0.f)
	{
		Context.AddError(FText::FromString(TEXT("RefillAmount가 0보다 크면 패지 않고 불에 넣을 수 있음")));
		Result = EDataValidationResult::Invalid;
	}

	if (!BlockMesh || !HalfMesh || !QuarterMesh)
	{
		Context.AddWarning(FText::FromString(TEXT("BlockMesh, HalfMesh, QuarterMesh 중 빈 것은 패는 동안 보이지 않음")));
	}

	return Result;
}
#endif
