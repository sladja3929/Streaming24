// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Loan.generated.h"

//정산 한 번에서 대출에 일어난 일
UENUM(BlueprintType)
enum class ELoanResult : uint8
{
	//상환일이 아님
	None,
	Paid,
	//모자라서 내지 못함. 다음 상환일에 함께 내야 함
	Overdue,
	//튜토리얼이 길어져 첫 상환일을 뒤로 미룸
	Postponed,
	//연체한 채로 다시 내지 못해 집을 잃음
	Foreclosed,
	PaidOff
};

//집을 산 대출의 진행 상태
USTRUCT(BlueprintType)
struct FLoanState
{
	GENERATED_BODY()

	//다음 상환 시각 (1일차 0시부터 누적한 게임 분). 아직 정하지 않았으면 INDEX_NONE이고 상환하지 않음
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	int32 NextPaymentMinutes = INDEX_NONE;

	//지나간 회차 수. 내지 못해 연체로 넘어간 회차도 포함
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	int32 PassedPayments = 0;

	//지난 상환일에 내지 못한 금액
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	double Overdue = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	bool bPaidOff = false;

	//집을 잃은 상태. 게임 오버
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	bool bForeclosed = false;
};

//다음 상환일에 낼 것
USTRUCT(BlueprintType)
struct FLoanPayment
{
	GENERATED_BODY()

	//더 낼 것이 없으면 INDEX_NONE
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	int32 TotalMinutes = INDEX_NONE;

	//연체한 금액까지 더한 값
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	double Amount = 0.0;

	//Amount 가운데 연체한 금액
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	double Overdue = 0.0;

	//이번 것까지 남은 상환 횟수
	UPROPERTY(BlueprintReadOnly, Category = "Loan")
	int32 RemainingCount = 0;

	bool IsValid() const { return TotalMinutes != INDEX_NONE; }
};

//상환 일정과 금액
struct FLoanTerms
{
	//회차마다 낼 금액
	TConstArrayView<double> Payments;

	int32 IntervalDays = 5;

	//첫 상환일의 가장 이른 날짜
	int32 FirstPaymentDay = 7;
};

//대출 상환 규칙. 월드를 모르는 계산만 담음
namespace LoanRules
{
	//지금부터 상환 간격이 온전히 남은 첫 상환 시각
	STREAMING24_API int32 GetFirstPaymentMinutes(const FLoanTerms& Terms, int32 TotalMinutes);

	STREAMING24_API FLoanPayment GetNextPayment(const FLoanTerms& Terms, const FLoanState& State);

	//상환일이면 낼 수 있는지 보고 상태를 넘김. 일부만 받지는 않음. OutPaid는 잔액에서 뺄 금액
	STREAMING24_API ELoanResult Settle(const FLoanTerms& Terms, int32 TotalMinutes, double Money, FLoanState& State, double& OutPaid);
}
