// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayPhase.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Misc/AutomationTest.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/MoneyFormat.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSettlementTests, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSettlementTests, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags SettlementTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoanRulesTest, "Streaming24.Progress.LoanRules", SettlementTestFlags)

bool FLoanRulesTest::RunTest(const FString& Parameters)
{
	constexpr int32 Day = GameTime::MinutesPerDay;
	const double Payments[] = { 100.0, 200.0 };
	const FLoanTerms Terms{ Payments, 5, 7 };
	TestEqual(TEXT("첫 상환은 7일차 0시"), LoanRules::GetFirstPaymentMinutes(Terms, Day + 720), 6 * Day);
	TestEqual(TEXT("늦게 시작하면 상환 간격만큼 뒤"), LoanRules::GetFirstPaymentMinutes(Terms, 10 * Day), 15 * Day);

	FLoanState State;
	double Paid = 0.0;
	TestTrue(TEXT("상환일을 정하기 전에는 내지 않음"), LoanRules::Settle(Terms, 100 * Day, 1000.0, State, Paid) == ELoanResult::None);
	State.NextPaymentMinutes = 6 * Day;
	TestTrue(TEXT("상환일 전"), LoanRules::Settle(Terms, 5 * Day, 1000.0, State, Paid) == ELoanResult::None && Paid == 0.0);

	const FLoanState Start = State;
	TestTrue(TEXT("금액이 꼭 맞아도 상환"), LoanRules::Settle(Terms, 6 * Day, 100.0, State, Paid) == ELoanResult::Paid && Paid == 100.0);
	FLoanPayment Next = LoanRules::GetNextPayment(Terms, State);
	TestTrue(TEXT("다음 회차"), Next.TotalMinutes == 11 * Day && Next.Amount == 200.0 && Next.RemainingCount == 1);

	const FLoanState BeforeLast = State;
	TestTrue(TEXT("완납"), LoanRules::Settle(Terms, 11 * Day, 200.0, State, Paid) == ELoanResult::PaidOff && !LoanRules::GetNextPayment(Terms, State).IsValid());
	TestTrue(TEXT("완납 뒤에는 내지 않음"), LoanRules::Settle(Terms, 100 * Day, 0.0, State, Paid) == ELoanResult::None && Paid == 0.0);

	State = Start;
	TestTrue(TEXT("모자라면 가져가지 않고 연체"), LoanRules::Settle(Terms, 6 * Day, 99.0, State, Paid) == ELoanResult::Overdue && Paid == 0.0);
	Next = LoanRules::GetNextPayment(Terms, State);
	TestTrue(TEXT("연체한 금액을 다음 회차에 더함"), Next.Amount == 300.0 && Next.Overdue == 100.0);
	FLoanState Recovered = State;
	TestTrue(TEXT("연체까지 갚으면 회복"), LoanRules::Settle(Terms, 11 * Day, 300.0, Recovered, Paid) == ELoanResult::PaidOff && Paid == 300.0 && Recovered.Overdue == 0.0);
	TestTrue(TEXT("연체한 채 또 모자라면 집을 잃음"), LoanRules::Settle(Terms, 11 * Day, 299.0, State, Paid) == ELoanResult::Foreclosed && State.bForeclosed && Paid == 0.0);

	State = BeforeLast;
	TestTrue(TEXT("마지막 회차 연체"), LoanRules::Settle(Terms, 11 * Day, 0.0, State, Paid) == ELoanResult::Overdue);
	Next = LoanRules::GetNextPayment(Terms, State);
	TestTrue(TEXT("연체한 금액만 한 번 더"), Next.TotalMinutes == 16 * Day && Next.Amount == 200.0 && Next.RemainingCount == 1);
	TestTrue(TEXT("늦은 완납"), LoanRules::Settle(Terms, 16 * Day, 200.0, State, Paid) == ELoanResult::PaidOff);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettlementTest, "Streaming24.Progress.Settlement", SettlementTestFlags)

bool FSettlementTest::RunTest(const FString& Parameters)
{
	//월드 없이 진행 상태 객체만 사용
	UStreamProgressSubsystem& Progress = *NewObject<UStreamProgressSubsystem>();
	constexpr int32 Day = GameTime::MinutesPerDay;
	TArray<FName> Events;
	double MoneyWhenSettled = 0.0;
	Progress.OnSettled.AddLambda([&](const FDailySettlement&)
	{
		Events.Add(TEXT("Settled"));
		MoneyWhenSettled = Progress.GetMoney();
	});
	Progress.OnGameOver.AddLambda([&Events]() { Events.Add(TEXT("GameOver")); });

	Progress.AddPendingRevenue(3.2049);
	TestEqual(TEXT("정산 전에는 잔액이 그대로"), Progress.GetMoney(), 0.0);
	Progress.Settle(Day);
	TestEqual(TEXT("한 번 알림"), Events.Num(), 1);
	TestEqual(TEXT("수익을 센트까지 지급"), Progress.GetMoney(), 3.2, 0.000001);
	TestEqual(TEXT("알릴 때는 잔액이 이미 바뀜"), MoneyWhenSettled, 3.2, 0.000001);
	TestEqual(TEXT("받을 수익은 비움"), Progress.GetPendingRevenue(), 0.0);
	TestEqual(TEXT("정산 시각 기록"), Progress.GetLastSettlement().TotalMinutes, Day);

	const double FirstPayment = UStreamTuningData::Get()->LoanPayments[0];
	FLoanState Loan;
	Loan.NextPaymentMinutes = 2 * Day;
	Progress.SetLoan(Loan);
	Progress.GetMissions().bTutorial = true;
	Progress.Settle(2 * Day);
	TestTrue(TEXT("튜토리얼에서는 첫 상환을 미룸"), Progress.GetLastSettlement().LoanResult == ELoanResult::Postponed && Progress.GetNextPayment().TotalMinutes > 2 * Day);
	Progress.Settle(2 * Day);
	TestTrue(TEXT("상환일이 그대로면 미뤘다고 알리지 않음"), Progress.GetLastSettlement().LoanResult == ELoanResult::None);

	Progress.GetMissions().bTutorial = false;
	Progress.SetLoan(Loan);
	Progress.AddPendingRevenue(FirstPayment);
	Progress.Settle(2 * Day);
	TestTrue(TEXT("그날 번 돈으로도 상환"), Progress.GetLastSettlement().LoanResult == ELoanResult::Paid);
	TestEqual(TEXT("상환한 뒤의 잔액"), Progress.GetMoney(), 3.2, 0.000001);

	Loan.Overdue = FirstPayment;
	Progress.SetLoan(Loan);
	Events.Reset();
	Progress.Settle(2 * Day);
	TestTrue(TEXT("정산을 알린 뒤 게임 오버"), Progress.IsGameOver() && Events == TArray<FName>({ TEXT("Settled"), TEXT("GameOver") }));
	TestEqual(TEXT("집을 잃을 때 돈은 가져가지 않음"), Progress.GetMoney(), 3.2, 0.000001);
	TestFalse(TEXT("게임 오버에서는 저장하지 않음"), Progress.SaveProgress() || Progress.SaveWake());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelClosureTest, "Streaming24.Progress.Closure", SettlementTestFlags)

bool FChannelClosureTest::RunTest(const FString& Parameters)
{
	UStreamProgressSubsystem& Progress = *NewObject<UStreamProgressSubsystem>();
	UChannelDefinition* Definition = NewObject<UChannelDefinition>();
	Definition->ChannelId = TEXT("Test");
	Progress.OpenChannel(*Definition);
	TestEqual(TEXT("처음 열 때는 초반 유입을 그대로 받음"), Progress.FindChannel(TEXT("Test"))->LaunchScale, 1.0);

	FChannelState& State = *Progress.FindChannel(TEXT("Test"));
	State.Subscribers = 700.0;
	State.TotalRevenue = 40.0;
	State.Freshness = 0.2;
	State.MaterialStock.Add(TEXT("Wood"), 4);
	int32 ClosedCount = 0;
	Progress.OnChannelClosed.AddLambda([&ClosedCount](FName) { ++ClosedCount; });

	Progress.GetMissions().bTutorial = true;
	TestFalse(TEXT("튜토리얼에서는 폐쇄할 수 없음"), Progress.CloseChannel(TEXT("Test")));
	Progress.GetMissions().bTutorial = false;

	TestTrue(TEXT("폐쇄"), Progress.CloseChannel(TEXT("Test")) && ClosedCount == 1);
	TestTrue(TEXT("폐쇄된 채널은 목록에서 빠짐"), !Progress.FindChannel(TEXT("Test")) && Progress.IsChannelClosed(TEXT("Test")));
	TestEqual(TEXT("누적 수익은 유지"), Progress.GetTotalRevenue(), 40.0, 0.0001);
	TestFalse(TEXT("모두 닫아도 게임 오버가 아님"), Progress.IsGameOver());
	TestFalse(TEXT("이미 닫은 채널은 폐쇄할 수 없음"), Progress.CloseChannel(TEXT("Test")));
	TestFalse(TEXT("폐쇄된 채널은 새로 개설할 수 없음"), Progress.OpenChannel(*Definition));

	TestTrue(TEXT("재개설"), Progress.ReopenChannel(*Definition));
	const FChannelState& Reopened = *Progress.FindChannel(TEXT("Test"));
	TestTrue(TEXT("구독자와 신선도는 처음부터"), Reopened.Subscribers == 0.0 && Reopened.Freshness == 1.0);
	TestEqual(TEXT("초반 유입은 처음보다 약함"), Reopened.LaunchScale, static_cast<double>(UStreamTuningData::Get()->ReopenLaunchScale), 0.0001);
	TestTrue(TEXT("재고와 수익은 유지"), Reopened.MaterialStock.FindRef(TEXT("Wood")) == 4 && Reopened.TotalRevenue == 40.0);
	TestFalse(TEXT("열려 있는 채널은 재개설할 수 없음"), Progress.ReopenChannel(*Definition));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMoneyFormatTest, "Streaming24.UI.MoneyFormat", SettlementTestFlags)

bool FMoneyFormatTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("정수 금액"), MoneyFormat::Text(600.0).ToString(), FString(TEXT("$600")));
	TestEqual(TEXT("센트"), MoneyFormat::Text(8.5).ToString(), FString(TEXT("$8.50")));
	TestEqual(TEXT("음수"), MoneyFormat::Text(-13.4).ToString(), FString(TEXT("-$13.40")));
	TestEqual(TEXT("부호 표시"), MoneyFormat::Text(3.0, true).ToString(), FString(TEXT("+$3")));
	TestEqual(TEXT("반올림해서 0이면 부호 없음"), MoneyFormat::Text(-0.001, true).ToString(), FString(TEXT("$0")));
	return true;
}

#endif
