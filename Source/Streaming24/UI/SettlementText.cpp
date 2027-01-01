// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/SettlementText.h"
#include "Clock/DayPhase.h"
#include "Progress/DailySettlement.h"
#include "UI/MoneyFormat.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSettlementText, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSettlementText, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "SettlementText"

FText SettlementText::Revenue(const FDailySettlement& Settlement)
{
	return FText::Format(LOCTEXT("Revenue", "하루 수익 {0}"), MoneyFormat::Text(Settlement.Revenue));
}

FText SettlementText::Loan(const FDailySettlement& Settlement)
{
	const FLoanPayment& Next = Settlement.NextPayment;

	switch (Settlement.LoanResult)
	{
	case ELoanResult::Paid:
		return FText::Format(LOCTEXT("Paid", "대출 상환 {0}. 남은 상환 {1}번, 다음은 {2} {3}"), MoneyFormat::Text(Settlement.LoanPaid), Next.RemainingCount, PaymentDay(Next.TotalMinutes), MoneyFormat::Text(Next.Amount));
	case ELoanResult::PaidOff:
		return FText::Format(LOCTEXT("PaidOff", "대출 상환 {0}. 대출을 모두 갚았습니다! 이제 온전히 내 집입니다"), MoneyFormat::Text(Settlement.LoanPaid));
	case ELoanResult::Overdue:
		return FText::Format(LOCTEXT("Overdue", "돈이 모자라 상환이 연체되었습니다. {0}에 {1}, 그때도 모자라면 집을 잃습니다"), PaymentDay(Next.TotalMinutes), MoneyFormat::Text(Next.Amount));
	case ELoanResult::Postponed:
		return FText::Format(LOCTEXT("Postponed", "첫 대출 상환일이 {0}로 미뤄졌습니다"), PaymentDay(Next.TotalMinutes));
	case ELoanResult::Foreclosed:
		return LOCTEXT("Foreclosed", "연체한 상환금을 갚지 못해 집을 잃었습니다");
	default:
		break;
	}

	const bool bDueTomorrow = Next.IsValid() && Next.TotalMinutes - Settlement.TotalMinutes <= GameTime::MinutesPerDay;

	if (!bDueTomorrow)
	{
		return FText::GetEmpty();
	}

	const FText Format = Next.Overdue > 0.0
		? LOCTEXT("OverdueTomorrow", "다음 0시는 대출 상환일입니다. 연체까지 {0}, 이번에도 모자라면 집을 잃습니다")
		: LOCTEXT("DueTomorrow", "다음 0시는 대출 상환일입니다. 상환금 {0}");
	return FText::Format(Format, MoneyFormat::Text(Next.Amount));
}

FText SettlementText::NextPayment(const FLoanPayment& Payment)
{
	if (!Payment.IsValid())
	{
		return LOCTEXT("NoPayment", "대출을 모두 갚았습니다");
	}

	const FText Overdue = Payment.Overdue > 0.0 ? FText::Format(LOCTEXT("IncludingOverdue", " (연체 {0} 포함)"), MoneyFormat::Text(Payment.Overdue)) : FText::GetEmpty();
	return FText::Format(LOCTEXT("NextPayment", "대출 상환 {0} {1}{2} · {3}번 남음"), PaymentDay(Payment.TotalMinutes), MoneyFormat::Text(Payment.Amount), Overdue, Payment.RemainingCount);
}

FText SettlementText::Stale()
{
	return LOCTEXT("Stale", "새로운 게 없어 시청자가 줄고 있어요");
}

FText SettlementText::PaymentDay(int32 TotalMinutes)
{
	return FText::Format(LOCTEXT("PaymentDay", "{0}일차 0시"), TotalMinutes / GameTime::MinutesPerDay + 1);
}

#undef LOCTEXT_NAMESPACE
