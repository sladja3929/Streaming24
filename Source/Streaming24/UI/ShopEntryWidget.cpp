// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ShopEntryWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ShopEntry"

void UShopEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Shop = GetWorld()->GetSubsystem<UShopSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	BuyButton->OnClicked.AddDynamic(this, &UShopEntryWidget::HandleBuyClicked);
}

void UShopEntryWidget::SetItem(const UShopItemDefinition& InItem)
{
	Item = &InItem;
	NameText->SetText(InItem.DisplayName);
	DescriptionText->SetText(InItem.Description);
	Refresh();
}

void UShopEntryWidget::Refresh()
{
	if (!Item || !Shop || !Progress)
	{
		return;
	}

	const EPurchaseResult Result = Shop->CheckPurchase(*Item);
	OwnedText->SetText(Item->GetOwnedText(*Progress));
	BuyButton->SetIsEnabled(Result == EPurchaseResult::Available);

	switch (Result)
	{
	case EPurchaseResult::SoldOut:
		BuyText->SetText(LOCTEXT("SoldOut", "구매 완료"));
		break;
	case EPurchaseResult::NotUsable:
		BuyText->SetText(LOCTEXT("NotUsable", "채널 필요"));
		break;
	default:
		BuyText->SetText(FText::Format(LOCTEXT("Price", "{0}원"), FText::AsNumber(FMath::CeilToInt64(Item->Price))));
		break;
	}
}

void UShopEntryWidget::HandleBuyClicked()
{
	//구매로 돈이 바뀌면 상점 화면이 전체 항목을 갱신
	if (Item && Shop)
	{
		Shop->Purchase(*Item);
	}
}

#undef LOCTEXT_NAMESPACE
