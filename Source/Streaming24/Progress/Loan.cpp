// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/Loan.h"
#include "Clock/DayPhase.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogLoan, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogLoan, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

int32 LoanRules::GetFirstPaymentMinutes(const FLoanTerms& Terms, int32 TotalMinutes)
{
	const int32 Day = FMath::Max(Terms.FirstPaymentDay - 1, TotalMinutes / GameTime::MinutesPerDay + Terms.IntervalDays);
	return Day * GameTime::MinutesPerDay;
}

FLoanPayment LoanRules::GetNextPayment(const FLoanTerms& Terms, const FLoanState& State)
{
	FLoanPayment Result;

	if (State.NextPaymentMinutes == INDEX_NONE || State.bPaidOff || State.bForeclosed || Terms.Payments.IsEmpty())
	{
		return Result;
	}

	const bool bHasPayment = Terms.Payments.IsValidIndex(State.PassedPayments);
	Result.TotalMinutes = State.NextPaymentMinutes;
	Result.Overdue = State.Overdue;
	Result.Amount = State.Overdue + (bHasPayment ? Terms.Payments[State.PassedPayments] : 0.0);
	//마지막 회차를 연체하면 연체한 금액만 한 번 더 냄
	Result.RemainingCount = bHasPayment ? Terms.Payments.Num() - State.PassedPayments : 1;
	return Result;
}

ELoanResult LoanRules::Settle(const FLoanTerms& Terms, int32 TotalMinutes, double Money, FLoanState& State, double& OutPaid)
{
	OutPaid = 0.0;
	const FLoanPayment Payment = GetNextPayment(Terms, State);

	if (!Payment.IsValid() || TotalMinutes < Payment.TotalMinutes)
	{
		return ELoanResult::None;
	}

	const bool bCanPay = Money >= Payment.Amount;

	if (!bCanPay && State.Overdue > 0.0)
	{
		State.bForeclosed = true;
		return ELoanResult::Foreclosed;
	}

	++State.PassedPayments;
	State.NextPaymentMinutes += FMath::Max(Terms.IntervalDays, 1) * GameTime::MinutesPerDay;

	if (!bCanPay)
	{
		State.Overdue = Payment.Amount;
		return ELoanResult::Overdue;
	}

	OutPaid = Payment.Amount;
	State.Overdue = 0.0;
	State.bPaidOff = State.PassedPayments >= Terms.Payments.Num();
	return State.bPaidOff ? ELoanResult::PaidOff : ELoanResult::Paid;
}
