// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

struct FDailySettlement;
struct FLoanPayment;

//HUD·수면 리포트·상점이 함께 쓰는 정산 문구
namespace SettlementText
{
	//하루 수익 한 줄
	FText Revenue(const FDailySettlement& Settlement);

	//상환 결과. 상환일이 아니었으면 내일이 상환일인지 알리고, 둘 다 아니면 빈 문구
	FText Loan(const FDailySettlement& Settlement);

	//다음 상환일과 금액. 낼 것이 없으면 다 갚았다는 말
	FText NextPayment(const FLoanPayment& Payment);

	//새로운 것이 없어 시청자가 줄고 있는 채널에 알리는 말
	FText Stale();

	//상환일. 예: 7일차 0시
	FText PaymentDay(int32 TotalMinutes);
}
