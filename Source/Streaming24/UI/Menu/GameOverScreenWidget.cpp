// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/GameOverScreenWidget.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Progress/StreamSessionSubsystem.h"
#include "UI/GameTimeText.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/MoneyFormat.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogGameOverScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogGameOverScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "GameOverScreen"

namespace
{
	constexpr float WakeButtonSpacing = 12.f;
}

void UGameOverScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	const UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	//자는 동안 잃었으면 지금은 깨어난 시각이므로 정산한 시각을 표시
	const FText Time = GameTimeText::DayAndClock(Progress->GetLastSettlement().TotalMinutes);
	SummaryText->SetText(FText::Format(LOCTEXT("Summary", "연체한 대출금을 갚지 못해 집을 잃었습니다.\n{0}, 누적 수익 {1}"), Time, MoneyFormat::Text(Progress->GetTotalRevenue())));

	NewGameButton->OnClicked.AddUObject(this, &UGameOverScreenWidget::HandleNewGame);
	TitleButton->OnClicked.AddUObject(this, &UGameOverScreenWidget::HandleTitle);
	BuildWakeList();
}

void UGameOverScreenWidget::BuildWakeList()
{
	WakeList->ClearChildren();
	WakeTitle->SetVisibility(ESlateVisibility::Collapsed);

	if (!WakeButtonClass)
	{
		DEBUG_LOG(TEXT("WakeButtonClass가 없어 기상 저장을 표시하지 않음"));
		return;
	}

	for (const FWakeSave& Wake : GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->FindWakeSaves())
	{
		if (UMenuButtonWidget* Button = CreateWidget<UMenuButtonWidget>(this, WakeButtonClass))
		{
			//가장 최근 저장을 강조
			Button->SetButtonStyle(WakeList->GetChildrenCount() == 0 ? EStreamButtonStyle::Primary : EStreamButtonStyle::Secondary);
			Button->SetLabel(FText::Format(LOCTEXT("Wake", "{0} 기상 · {1} · 채널 {2}개"), GameTimeText::DayAndClock(Wake.TotalMinutes), MoneyFormat::Text(Wake.Money), Wake.ChannelCount));
			Button->OnClicked.AddUObject(this, &UGameOverScreenWidget::HandleWake, Wake.SlotIndex);
			Button->SetPadding(FMargin(0.f, 0.f, 0.f, WakeButtonSpacing));
			WakeList->AddChild(Button);
			WakeTitle->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}

void UGameOverScreenWidget::HandleWake(int32 SlotIndex)
{
	if (GetWorld()->GetSubsystem<UStreamProgressSubsystem>()->LoadWakeSave(SlotIndex))
	{
		EnterGame();
		return;
	}

	StatusText->SetText(LOCTEXT("LoadFailed", "저장을 불러오지 못했습니다"));
}

void UGameOverScreenWidget::HandleNewGame()
{
	AskNewGame();
}

void UGameOverScreenWidget::HandleTitle()
{
	GetGameInstance()->GetSubsystem<UStreamSessionSubsystem>()->ReturnToTitle();
}

#undef LOCTEXT_NAMESPACE
