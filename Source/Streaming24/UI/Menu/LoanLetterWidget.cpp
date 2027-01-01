// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/LoanLetterWidget.h"
#include "Components/TextBlock.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/MoneyFormat.h"
#include "UI/SettlementText.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogLoanLetterWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogLoanLetterWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "LoanLetterWidget"

void ULoanLetterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	StartButton->OnClicked.AddUObject(this, &ULoanLetterWidget::RequestClose);

	const UStreamTuningData* Tuning = UStreamTuningData::Get();
	const FLoanPayment First = GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->GetNextPayment();
	double Total = 0.0;

	for (const double Payment : Tuning->LoanPayments)
	{
		Total += Payment;
	}

	if (!First.IsValid())
	{
		DEBUG_LOG(TEXT("상환 일정이 없어 편지에 조건을 적지 않음"));
		TermsText->SetText(FText::GetEmpty());
		return;
	}

	TermsText->SetText(FText::Format(LOCTEXT("Terms", "첫 상환  {0}, {1}\n상환 주기  {2}일마다, 모두 {3}번\n갚을 돈  모두 {4}"),
		SettlementText::PaymentDay(First.TotalMinutes), MoneyFormat::Text(First.Amount), Tuning->LoanIntervalDays, First.RemainingCount, MoneyFormat::Text(Total)));
}

#undef LOCTEXT_NAMESPACE
