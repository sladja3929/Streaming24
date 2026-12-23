// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ShopScreenWidget.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"
#include "UI/ShopEntryWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ShopScreen"

void UShopScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	BuildEntries();
}

void UShopScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (Progress)
	{
		Progress->OnMoneyChanged.AddUniqueDynamic(this, &UShopScreenWidget::HandleMoneyChanged);
		HandleMoneyChanged(Progress->GetMoney());
	}
}

void UShopScreenWidget::BuildEntries()
{
	const UShopSubsystem* Shop = GetWorld()->GetSubsystem<UShopSubsystem>();
	ItemList->ClearChildren();
	Entries.Reset();

	if (!Shop || !EntryClass)
	{
		DEBUG_LOG(TEXT("상점이나 EntryClass가 없어 목록을 만들지 않음"));
		return;
	}

	for (const UShopItemDefinition* Item : Shop->GetItems())
	{
		UShopEntryWidget* Entry = Item ? CreateWidget<UShopEntryWidget>(this, EntryClass) : nullptr;

		if (Entry)
		{
			ItemList->AddChild(Entry);
			Entry->SetItem(*Item);
			Entries.Add(Entry);
		}
	}
}

void UShopScreenWidget::HandleMoneyChanged(double NewMoney)
{
	//살 수 있는 금액보다 많아 보이지 않도록 내림
	MoneyText->SetText(FText::Format(LOCTEXT("Money", "보유 {0}원"), FText::AsNumber(FMath::FloorToInt64(NewMoney))));

	const double Target = UStreamTuningData::Get()->TargetRevenue;
	const FText Total = FText::AsNumber(FMath::FloorToInt64(Progress->GetTotalRevenue()));

	if (Progress->IsGoalReached())
	{
		GoalText->SetText(FText::Format(LOCTEXT("GoalReached", "목표 달성! 누적 수익 {0}원"), Total));
	}
	else if (Target > 0.0)
	{
		GoalText->SetText(FText::Format(LOCTEXT("Goal", "누적 수익 {0} / 목표 {1}원"), Total, FText::AsNumber(FMath::CeilToInt64(Target))));
	}
	else
	{
		GoalText->SetText(FText::GetEmpty());
	}

	for (UShopEntryWidget* Entry : Entries)
	{
		Entry->Refresh();
	}
}

void UShopScreenWidget::NativeDestruct()
{
	if (Progress)
	{
		Progress->OnMoneyChanged.RemoveDynamic(this, &UShopScreenWidget::HandleMoneyChanged);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
