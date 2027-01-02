// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/LoanLetterWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/ChannelNameDialogWidget.h"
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
	NameDialog->OnClosed.BindUObject(this, &ULoanLetterWidget::HandleDialogClosed);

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

FReply ULoanLetterWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	//글 칸은 Escape를 받으면 포커스만 놓으므로, 한 번에 개설 창이 닫히도록 먼저 받음
	if (NameDialog->IsOpen() && InKeyEvent.GetKey() == EKeys::Escape)
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void ULoanLetterWidget::RequestClose()
{
	if (NameDialog->IsOpen())
	{
		NameDialog->Close();
		return;
	}

	if (const UChannelDefinition* Channel = FindFirstChannel())
	{
		NameDialog->Open(*Channel, nullptr, LOCTEXT("FirstChannelTitle", "첫 채널 만들기"),
			FText::Format(LOCTEXT("FirstChannelBody", "{0} 채널로 방송을 시작합니다. 이름을 짓고 아이콘을 골라 주세요. 채널 이름은 지금 한 번만 정할 수 있고, 비워 두면 기본 이름으로 만듭니다."), Channel->DisplayName),
			LOCTEXT("FirstChannelAction", "개설하기"), true, UChannelNameDialogWidget::FOnNamed::CreateUObject(this, &ULoanLetterWidget::OpenFirstChannel, Channel->ChannelId));
		return;
	}

	Super::RequestClose();
}

const UChannelDefinition* ULoanLetterWidget::FindFirstChannel() const
{
	UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	if (bChannelOpened || !Progress->GetMissions().bTutorial)
	{
		return nullptr;
	}

	for (const AChannelStation* Station : GetWorld()->GetSubsystem<UBroadcastSimSubsystem>()->GetStations())
	{
		const UChannelDefinition* Definition = Station->GetDefinition();

		if (Definition->bOpenAtNewGame && Progress->FindChannel(Definition->ChannelId))
		{
			return Definition;
		}
	}

	return nullptr;
}

FText ULoanLetterWidget::OpenFirstChannel(const FString& Name, const FString& Title, const FChannelIcon& Icon, FName ChannelId)
{
	//채널의 상태는 새 게임을 시작할 때 이미 만들어져 있어 이름과 아이콘만 넣음
	UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	Progress->NameChannel(ChannelId, Name);
	Progress->SetChannelProfile(ChannelId, Title, Icon);
	bChannelOpened = true;
	return FText::GetEmpty();
}

void ULoanLetterWidget::HandleDialogClosed()
{
	if (bChannelOpened)
	{
		Super::RequestClose();
	}
	else
	{
		//닫기 키가 계속 듣도록 포커스를 편지에 둠
		SetKeyboardFocus();
	}
}

#undef LOCTEXT_NAMESPACE
