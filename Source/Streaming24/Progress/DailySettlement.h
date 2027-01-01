// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Progress/Loan.h"
#include "DailySettlement.generated.h"

//매일 0시에 하는 정산 한 번의 결과. 금액은 센트까지 반올림한 달러
USTRUCT(BlueprintType)
struct FDailySettlement
{
	GENERATED_BODY()

	//정산한 시각 (1일차 0시부터 누적한 게임 분). 아직 정산한 적이 없으면 INDEX_NONE
	UPROPERTY(BlueprintReadOnly, Category = "Settlement")
	int32 TotalMinutes = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Settlement")
	double Revenue = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Settlement")
	ELoanResult LoanResult = ELoanResult::None;

	//갚은 금액. 상환일이 아니거나 내지 못했으면 0
	UPROPERTY(BlueprintReadOnly, Category = "Settlement")
	double LoanPaid = 0.0;

	//이번 정산 다음에 낼 것
	UPROPERTY(BlueprintReadOnly, Category = "Settlement")
	FLoanPayment NextPayment;

	//새로운 것이 없어 시청자가 줄고 있는 채널
	UPROPERTY(BlueprintReadOnly, Category = "Settlement")
	TArray<FName> StaleChannels;

	bool IsValid() const { return TotalMinutes != INDEX_NONE; }
};
