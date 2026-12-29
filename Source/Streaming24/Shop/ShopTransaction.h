// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/ChannelModifiers.h"

class UShopItemDefinition;
class UStreamProgressSubsystem;

enum class EPurchaseResult : uint8
{
	Available,
	NotEnoughMoney,
	SoldOut,
	//앞 단계 항목을 먼저 사야 하는 경우
	RequiredItemMissing,
	//먼저 해야 하는 행동을 채우지 못한 경우
	RequiredActionMissing,
	//산 것을 모두 넣을 자리가 없는 경우
	StorageFull,
	//채널이 개설되지 않았거나 데이터·레벨 구성이 맞지 않아 효과를 낼 수 없는 경우
	NotUsable
};

//구매 규칙. 진행 상태 외에 월드를 필요로 하지 않음
namespace ShopTransaction
{
	STREAMING24_API EPurchaseResult Check(const UShopItemDefinition& Item, const UStreamProgressSubsystem& Progress);

	//Available이면 돈을 빼고 효과를 적용한 뒤 Available 반환. 그 외에는 상태를 바꾸지 않고 이유 반환
	STREAMING24_API EPurchaseResult Purchase(const UShopItemDefinition& Item, UStreamProgressSubsystem& Progress);

	//산 항목이 채널에 주는 보정의 합. 치운 꾸미기도 포함
	STREAMING24_API FChannelModifiers CollectModifiers(TConstArrayView<TObjectPtr<UShopItemDefinition>> Items, const UStreamProgressSubsystem& Progress, FName ChannelId);
}
