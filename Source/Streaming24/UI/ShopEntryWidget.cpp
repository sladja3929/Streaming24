// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ShopEntryWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Data/ChannelDefinition.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"
#include "UI/MoneyFormat.h"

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

	OwnedText->SetText(Item->GetOwnedText(*Progress));

	//산 꾸미기는 구매 버튼으로 놓거나 치움
	if (const UDecorShopItem* Decor = Cast<UDecorShopItem>(Item); Decor && Decor->IsOwned(*Progress))
	{
		BuyButton->SetIsEnabled(true);
		BuyText->SetText(Decor->IsPlaced(*Progress) ? LOCTEXT("Hide", "치우기") : LOCTEXT("Place", "놓기"));
		return;
	}

	const EPurchaseResult Result = Shop->CheckPurchase(*Item);
	BuyButton->SetIsEnabled(Result == EPurchaseResult::Available);

	switch (Result)
	{
	case EPurchaseResult::SoldOut:
		BuyText->SetText(LOCTEXT("SoldOut", "구매 완료"));
		break;
	case EPurchaseResult::RequiredItemMissing:
		OwnedText->SetText(FText::Format(LOCTEXT("RequiredItem", "{0}|hpp(을,를) 먼저 구매해 주세요"), Item->RequiredItem->DisplayName));
		BuyText->SetText(LOCTEXT("RequiredItemMissing", "앞 단계 필요"));
		break;
	case EPurchaseResult::RequiredActionMissing:
		OwnedText->SetText(FText::Format(LOCTEXT("RequiredAction", "{0} {1}/{2}"), Item->RequiredActionName, Item->GetActionCount(*Progress), Item->RequiredActionCount));
		BuyText->SetText(LOCTEXT("RequiredActionMissing", "잠김"));
		break;
	case EPurchaseResult::StorageFull:
		BuyText->SetText(LOCTEXT("StorageFull", "자리 부족"));
		break;
	case EPurchaseResult::TutorialLocked:
		OwnedText->SetText(LOCTEXT("TutorialLockedReason", "튜토리얼을 마치면 살 수 있습니다"));
		BuyText->SetText(LOCTEXT("TutorialLocked", "잠김"));
		break;
	case EPurchaseResult::MoneyReserved:
		OwnedText->SetText(FText::Format(LOCTEXT("MoneyReservedReason", "{0} 살 돈을 남겨 주세요"), Shop->GetReservedItem()->DisplayName));
		BuyText->SetText(MoneyFormat::Text(Item->Price));
		break;
	case EPurchaseResult::NotUsable:
		if (Item->Channel && Progress->IsChannelClosed(Item->Channel->ChannelId))
		{
			OwnedText->SetText(LOCTEXT("ClosedReason", "방송 화면에서 채널을 다시 열면 살 수 있습니다"));
		}
		//채널을 여는 세트를 사야 그 채널의 나머지 항목이 풀림
		else if (const UChannelShopItem* Set = Item->Channel ? Shop->FindChannelSet(*Item->Channel) : nullptr; Set && Set != Item)
		{
			OwnedText->SetText(FText::Format(LOCTEXT("RequiredSet", "{0}|hpp(을,를) 먼저 구매해 주세요"), Set->DisplayName));
		}

		BuyText->SetText(LOCTEXT("NotUsable", "채널 필요"));
		break;
	default:
		BuyText->SetText(MoneyFormat::Text(Item->Price));
		break;
	}
}

void UShopEntryWidget::HandleBuyClicked()
{
	if (!Item || !Shop || !Progress)
	{
		return;
	}

	if (const UDecorShopItem* Decor = Cast<UDecorShopItem>(Item); Decor && Decor->IsOwned(*Progress))
	{
		Decor->SetPlaced(*Progress, !Decor->IsPlaced(*Progress));
		Refresh();
		return;
	}

	//구매로 돈이 바뀌면 상점 화면이 전체 항목을 갱신
	Shop->Purchase(*Item);
}

#undef LOCTEXT_NAMESPACE
