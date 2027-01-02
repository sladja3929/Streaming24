// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UShopItemDefinition;
class UShopSubsystem;
class UStreamProgressSubsystem;
enum class EPurchaseResult : uint8;

//상점과 PC 방송 탭이 함께 쓰는 구매 안내
namespace PurchaseText
{
	//살 수 없는 이유와 먼저 할 일. 살 수 있거나 버튼 글만으로 알 수 있으면 빈 문구
	FText Reason(const UShopItemDefinition& Item, EPurchaseResult Result, const UShopSubsystem& Shop, const UStreamProgressSubsystem& Progress);
}
