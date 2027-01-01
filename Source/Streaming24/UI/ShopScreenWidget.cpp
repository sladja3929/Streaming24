// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ShopScreenWidget.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"
#include "UI/MoneyFormat.h"
#include "UI/SettlementText.h"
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
		Progress->OnChannelOpened.AddUObject(this, &UShopScreenWidget::HandleChannelChanged);
		Progress->OnChannelClosed.AddUObject(this, &UShopScreenWidget::HandleChannelChanged);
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

void UShopScreenWidget::HandleChannelChanged(FName ChannelId)
{
	BuildEntries();
}

void UShopScreenWidget::HandleMoneyChanged(double NewMoney)
{
	MoneyText->SetText(FText::Format(LOCTEXT("Money", "보유 {0}"), MoneyFormat::Text(NewMoney)));
	//상환은 정산에서 돈과 함께 바뀜
	GoalText->SetText(SettlementText::NextPayment(Progress->GetNextPayment()));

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
		Progress->OnChannelOpened.RemoveAll(this);
		Progress->OnChannelClosed.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
