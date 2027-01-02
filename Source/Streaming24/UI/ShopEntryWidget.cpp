// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ShopEntryWidget.h"
#include "Components/Image.h"
#include "Data/ChannelDefinition.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"
#include "Shop/ShopTransaction.h"
#include "UI/MoneyFormat.h"
#include "UI/PurchaseText.h"
#include "UI/Theme/ThemeWidgets.h"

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
	PriceText->SetText(MoneyFormat::Text(InItem.Price));
	PhotoImage->SetVisibility(InItem.Photo.IsNull() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);

	if (!InItem.Photo.IsNull())
	{
		PhotoImage->SetBrushFromSoftTexture(InItem.Photo);
	}

	Refresh();
}

void UShopEntryWidget::Refresh()
{
	if (!Item || !Shop || !Progress)
	{
		return;
	}

	ChannelText->SetText(Item->Channel ? Progress->GetChannelName(*Item->Channel) : FText::GetEmpty());
	OwnedText->SetText(Item->GetOwnedText(*Progress));
	OwnedText->SetColorRole(Item->IsOwnedTextNextStep(*Progress) ? EStreamUIColor::ShopAccent : EStreamUIColor::SiteTextMuted);

	//산 꾸미기는 구매 버튼으로 놓거나 치움
	if (const UDecorShopItem* Decor = Cast<UDecorShopItem>(Item); Decor && Decor->IsOwned(*Progress))
	{
		SetBuyButton(Decor->IsPlaced(*Progress) ? LOCTEXT("Hide", "치우기") : LOCTEXT("Place", "놓기"), EStreamButtonStyle::SiteSecondary, true);
		return;
	}

	const EPurchaseResult Result = Shop->CheckPurchase(*Item);

	if (const FText Reason = PurchaseText::Reason(*Item, Result, *Shop, *Progress); !Reason.IsEmpty())
	{
		OwnedText->SetText(Reason);
		OwnedText->SetColorRole(EStreamUIColor::ShopAccent);
	}

	FText Label;

	switch (Result)
	{
	case EPurchaseResult::NotEnoughMoney:
		Label = LOCTEXT("NotEnoughMoney", "잔액 부족");
		break;
	case EPurchaseResult::SoldOut:
		Label = LOCTEXT("SoldOut", "구매 완료");
		break;
	case EPurchaseResult::RequiredItemMissing:
		Label = LOCTEXT("RequiredItemMissing", "앞 단계 필요");
		break;
	case EPurchaseResult::RequiredActionMissing:
	case EPurchaseResult::TutorialLocked:
		Label = LOCTEXT("Locked", "잠김");
		break;
	case EPurchaseResult::StorageFull:
		Label = LOCTEXT("StorageFull", "자리 부족");
		break;
	case EPurchaseResult::NotUsable:
		Label = LOCTEXT("NotUsable", "세트 필요");
		break;
	case EPurchaseResult::Available:
	case EPurchaseResult::MoneyReserved:
		Label = LOCTEXT("Buy", "구매하기");
		break;
	}

	SetBuyButton(Label, EStreamButtonStyle::ShopPrimary, Result == EPurchaseResult::Available);
}

void UShopEntryWidget::SetBuyButton(const FText& Label, EStreamButtonStyle Style, bool bEnabled)
{
	BuyText->SetText(Label);
	BuyText->SetColorRole(bEnabled ? UStreamUITheme::GetContentColor(Style) : EStreamUIColor::SiteTextMuted);
	BuyButton->SetButtonStyle(Style);
	BuyButton->SetIsEnabled(bEnabled);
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
