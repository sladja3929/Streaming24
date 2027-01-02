// Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Campfire/CampfireBehavior.h"
#include "Clock/DayPhase.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Misc/AutomationTest.h"
#include "Progress/ChannelNames.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/MoneyFormat.h"
#include "UI/Theme/StreamUITheme.h"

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
	Definition->DisplayName = INVTEXT("채널 종류");
	Definition->Behavior = NewObject<UCampfireBehavior>(Definition);
	Progress.OpenChannel(*Definition);
	Progress.NameChannel(TEXT("Test"), TEXT("내 채널"));
	Progress.SetChannelProfile(TEXT("Test"), TEXT(""), { TEXT("Picture_Cat"), TEXT("Blue") });
	TestEqual(TEXT("처음 열 때는 초반 유입을 그대로 받음"), Progress.FindChannel(TEXT("Test"))->LaunchScale, 1.0);

	FChannelState& State = *Progress.FindChannel(TEXT("Test"));
	State.Subscribers = 700.0;
	State.TotalRevenue = 40.0;
	State.Freshness = 0.2;
	State.PastDays.AddDefaulted();
	State.Today.Revenue = 3.0;
	State.MaterialStock.Add(TEXT("Wood"), 4);
	State.Campfire.bOut = false;
	State.Campfire.Dampness = 0.3f;
	State.LoadedMaterialId = TEXT("Disc");
	State.Record.bBackSide = true;
	int32 ClosedCount = 0;
	Progress.OnChannelClosed.AddLambda([&ClosedCount](FName) { ++ClosedCount; });

	Progress.GetMissions().bTutorial = true;
	TestFalse(TEXT("튜토리얼에서는 폐쇄할 수 없음"), Progress.CloseChannel(TEXT("Test")));
	Progress.GetMissions().bTutorial = false;

	TestTrue(TEXT("폐쇄"), Progress.CloseChannel(TEXT("Test")) && ClosedCount == 1);
	TestTrue(TEXT("폐쇄된 채널은 목록에서 빠짐"), !Progress.FindChannel(TEXT("Test")) && Progress.IsChannelClosed(TEXT("Test")));
	const FChannelState* Kept = Progress.FindOpenOrClosedChannel(TEXT("Test"));
	TestTrue(TEXT("집에 남는 장비의 상태는 계속 찾을 수 있고 타던 불도 그대로"), Kept && !Kept->Campfire.bOut && Kept->MaterialStock.FindRef(TEXT("Wood")) == 4);
	TestEqual(TEXT("누적 수익은 유지"), Progress.GetTotalRevenue(), 40.0, 0.0001);
	TestFalse(TEXT("모두 닫아도 게임 오버가 아님"), Progress.IsGameOver());
	TestFalse(TEXT("이미 닫은 채널은 폐쇄할 수 없음"), Progress.CloseChannel(TEXT("Test")));

	TestEqual(TEXT("폐쇄하면 개설 전처럼 종류 이름으로 표시"), Progress.GetChannelName(*Definition).ToString(), FString(TEXT("채널 종류")));
	TestFalse(TEXT("폐쇄된 채널은 이름과 설정을 바꿀 수 없음"), Progress.NameChannel(TEXT("Test"), TEXT("다른 이름")) || Progress.SetChannelProfile(TEXT("Test"), TEXT(""), FChannelIcon()));

	TestTrue(TEXT("재개설"), Progress.OpenChannel(*Definition));
	const FChannelState& Reopened = *Progress.FindChannel(TEXT("Test"));
	TestTrue(TEXT("전에 지은 이름과 고른 아이콘은 이어지지 않음"), Reopened.ChannelName.IsEmpty() && Reopened.BroadcastTitle.IsEmpty() && Reopened.Icon == FChannelIcon());
	TestTrue(TEXT("구독자와 신선도는 처음부터"), Reopened.Subscribers == 0.0 && Reopened.Freshness == 1.0);
	TestEqual(TEXT("초반 유입은 처음보다 약함"), Reopened.LaunchScale, static_cast<double>(UStreamTuningData::Get()->ReopenLaunchScale), 0.0001);
	TestTrue(TEXT("하루 기록은 처음부터"), Reopened.PastDays.IsEmpty() && Reopened.Today.Revenue == 0.0);
	TestTrue(TEXT("재개설하면서 새 이름을 정함"), Progress.NameChannel(TEXT("Test"), TEXT("새 채널")) && Progress.GetChannelName(*Definition).ToString() == TEXT("새 채널"));
	TestFalse(TEXT("재개설해도 타던 불이 이어짐"), Reopened.Campfire.bOut || Reopened.Campfire.Dampness != 0.3f);
	TestTrue(TEXT("틀던 판도 그대로"), Reopened.LoadedMaterialId == TEXT("Disc") && Reopened.Record.bBackSide);
	TestTrue(TEXT("재고와 수익은 유지"), Reopened.MaterialStock.FindRef(TEXT("Wood")) == 4 && Reopened.TotalRevenue == 40.0);
	TestFalse(TEXT("열려 있는 채널은 다시 개설할 수 없음"), Progress.OpenChannel(*Definition));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelEquipmentTest, "Streaming24.Progress.Equipment", SettlementTestFlags)

bool FChannelEquipmentTest::RunTest(const FString& Parameters)
{
	UStreamProgressSubsystem& Progress = *NewObject<UStreamProgressSubsystem>();
	UChannelDefinition* Definition = NewObject<UChannelDefinition>();
	Definition->ChannelId = TEXT("Test");
	TArray<FName> Events;
	Progress.OnEquipmentAdded.AddLambda([&Events](FName) { Events.Add(TEXT("Equipment")); });
	Progress.OnChannelOpened.AddLambda([&Events](FName) { Events.Add(TEXT("Opened")); });

	TestTrue(TEXT("장비 들임"), Progress.AddEquipment(*Definition) && Events == TArray<FName>({ TEXT("Equipment") }));
	TestFalse(TEXT("이미 가진 장비는 다시 들이지 않음"), Progress.AddEquipment(*Definition));
	TestTrue(TEXT("장비만으로는 채널이 열리지 않음"), !Progress.FindChannel(TEXT("Test")) && Progress.IsChannelClosed(TEXT("Test")));

	FChannelState& Equipment = *Progress.FindOpenOrClosedChannel(TEXT("Test"));
	Equipment.MaterialStock.Add(TEXT("Disc"), 1);
	Equipment.LoadedMaterialId = TEXT("Disc");

	TestTrue(TEXT("개설"), Progress.OpenChannel(*Definition) && Events == TArray<FName>({ TEXT("Equipment"), TEXT("Opened") }));
	const FChannelState& Opened = *Progress.FindChannel(TEXT("Test"));
	TestTrue(TEXT("개설 전에 쓰던 장비가 그대로 이어짐"), Opened.LoadedMaterialId == TEXT("Disc") && Opened.MaterialStock.FindRef(TEXT("Disc")) == 1);
	TestEqual(TEXT("장비를 먼저 들였어도 첫 개설은 초반 유입을 그대로 받음"), Opened.LaunchScale, 1.0);
	TestFalse(TEXT("열린 채널의 장비는 다시 들이지 않음"), Progress.AddEquipment(*Definition));

	TestTrue(TEXT("폐쇄 뒤 재개설"), Progress.CloseChannel(TEXT("Test")) && Progress.OpenChannel(*Definition));
	TestEqual(TEXT("재개설의 초반 유입은 처음보다 약함"), Progress.FindChannel(TEXT("Test"))->LaunchScale, static_cast<double>(UStreamTuningData::Get()->ReopenLaunchScale), 0.0001);

	FLoanState Loan;
	Loan.bForeclosed = true;
	Progress.CloseChannel(TEXT("Test"));
	Progress.SetLoan(Loan);
	TestFalse(TEXT("게임 오버에서는 개설할 수 없음"), Progress.OpenChannel(*Definition));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelNamesTest, "Streaming24.Progress.ChannelNames", SettlementTestFlags)

bool FChannelNamesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("앞뒤 공백과 줄바꿈은 빼거나 공백으로 바꿈"), ChannelNames::Clean(TEXT("  비 오는\n밤 \t"), 20), FString(TEXT("비 오는 밤")));
	TestEqual(TEXT("최대 길이에 맞춰 자름"), ChannelNames::Clean(TEXT("가나다라마"), 3), FString(TEXT("가나다")));
	TestTrue(TEXT("공백뿐이면 빈 이름"), ChannelNames::Clean(TEXT(" \n "), 20).IsEmpty());
	TestTrue(TEXT("보이지 않는 글자뿐이면 빈 이름"), ChannelNames::Clean(TEXT("\x3164\x200B"), 20).IsEmpty());

	UStreamProgressSubsystem& Progress = *NewObject<UStreamProgressSubsystem>();
	UChannelDefinition* Definition = NewObject<UChannelDefinition>();
	Definition->ChannelId = TEXT("Test");
	Definition->DisplayName = INVTEXT("채널 종류");
	Definition->DefaultChannelName = INVTEXT("기본 채널");
	TestEqual(TEXT("개설 전에는 종류 이름"), Progress.GetChannelName(*Definition).ToString(), FString(TEXT("채널 종류")));
	TestEqual(TEXT("방송 제목이 없는 채널은 종류 이름으로 대신함"), Progress.GetBroadcastTitle(*Definition).ToString(), FString(TEXT("채널 종류")));
	Definition->BroadcastTitle = INVTEXT("기본 방송");

	TestFalse(TEXT("개설하지 않은 채널의 이름은 지을 수 없음"), Progress.NameChannel(TEXT("Test"), TEXT("이름")) || Progress.SetChannelProfile(TEXT("Test"), TEXT("방송"), FChannelIcon()));
	Progress.OpenChannel(*Definition);
	TestEqual(TEXT("이름을 짓지 않고 개설하면 기본 이름"), Progress.GetChannelName(*Definition).ToString(), FString(TEXT("기본 채널")));

	FName Renamed;
	Progress.OnChannelProfileChanged.AddLambda([&Renamed](FName ChannelId) { Renamed = ChannelId; });
	TestTrue(TEXT("이름 짓기"), Progress.NameChannel(TEXT("Test"), TEXT(" 내 채널 ")) && Renamed == TEXT("Test"));
	TestTrue(TEXT("방송 제목과 아이콘 바꾸기"), Progress.SetChannelProfile(TEXT("Test"), TEXT("  "), FChannelIcon()));
	TestEqual(TEXT("지은 채널 이름"), Progress.GetChannelName(*Definition).ToString(), FString(TEXT("내 채널")));
	TestEqual(TEXT("비워 둔 방송 이름은 기본 이름"), Progress.GetBroadcastTitle(*Definition).ToString(), FString(TEXT("기본 방송")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChannelIconTest, "Streaming24.UI.ChannelIcon", SettlementTestFlags)

bool FChannelIconTest::RunTest(const FString& Parameters)
{
	const UStreamUITheme& Theme = *UStreamUITheme::Get();

	for (const FName Picture : Theme.ChannelPictures)
	{
		TestNotNull(FString::Printf(TEXT("고를 수 있는 그림이 테마에 있음: %s"), *Picture.ToString()), Theme.FindIcon(Picture));
	}

	for (const TPair<FName, FName>& Default : Theme.DefaultChannelColors)
	{
		TestTrue(FString::Printf(TEXT("기본 배경색이 고를 수 있는 색에 있음: %s"), *Default.Key.ToString()), Theme.ChannelIconColors.Contains(Default.Value));
	}

	const FChannelIcon Basic = Theme.ResolveChannelIcon(TEXT("Campfire"), FChannelIcon());
	TestTrue(TEXT("고르지 않으면 채널의 기본 아이콘"), Basic == FChannelIcon{ TEXT("Channel_Campfire"), TEXT("Orange") });
	const FChannelIcon Chosen{ TEXT("Picture_Cat"), TEXT("Blue") };
	TestTrue(TEXT("고른 아이콘"), Theme.ResolveChannelIcon(TEXT("Campfire"), Chosen) == Chosen);
	TestTrue(TEXT("없어진 그림과 색은 기본으로 대신함"), Theme.ResolveChannelIcon(TEXT("Campfire"), { TEXT("Removed"), TEXT("Removed") }) == Basic);
	TestTrue(TEXT("테마에는 있지만 고를 수 없는 그림도 기본으로 대신함"), Theme.FindIcon(TEXT("Live")) && Theme.ResolveChannelIcon(TEXT("Campfire"), { TEXT("Live"), TEXT("Orange") }) == Basic);
	const FChannelIcon Unknown = Theme.ResolveChannelIcon(TEXT("Unknown"), FChannelIcon());
	TestTrue(TEXT("모르는 채널도 그릴 수 있는 아이콘"), Theme.FindIcon(Unknown.Picture) && Theme.ChannelIconColors.Contains(Unknown.Color));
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
