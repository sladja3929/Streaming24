// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ShopScreenWidget.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/DecorShopItem.h"
#include "Shop/ShopSubsystem.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/MoneyFormat.h"
#include "UI/SettlementText.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogShopScreenWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogShopScreenWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ShopScreen"

namespace
{
	EShopCategory GetCategory(const UShopItemDefinition& Item)
	{
		if (Item.IsA<UChannelShopItem>())
		{
			return EShopCategory::ChannelSet;
		}

		if (Item.IsA<UMaterialShopItem>())
		{
			return EShopCategory::Material;
		}

		return Item.IsA<UDecorShopItem>() ? EShopCategory::Decor : EShopCategory::Equipment;
	}

	FText GetShopCategoryText(EShopCategory Category)
	{
		switch (Category)
		{
		case EShopCategory::ChannelSet:
			return LOCTEXT("ChannelSet", "시작 세트");
		case EShopCategory::Material:
			return LOCTEXT("Material", "재료");
		case EShopCategory::Equipment:
			return LOCTEXT("Equipment", "장비");
		case EShopCategory::Decor:
			return LOCTEXT("Decor", "꾸미기");
		default:
			return LOCTEXT("All", "전체 상품");
		}
	}
}

void UShopScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	BuildCategories();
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
		Progress->OnChannelProfileChanged.AddUObject(this, &UShopScreenWidget::HandleProfileChanged);
		HandleMoneyChanged(Progress->GetMoney());
	}
}

void UShopScreenWidget::BuildCategories()
{
	CategoryList->ClearChildren();
	CategoryButtons.Reset();

	if (!CategoryClass)
	{
		DEBUG_LOG(TEXT("CategoryClass가 없어 상품 분류를 만들지 않음"));
		return;
	}

	for (int32 Index = 0; Index < static_cast<int32>(EShopCategory::Count); ++Index)
	{
		if (UMenuButtonWidget* Button = CreateWidget<UMenuButtonWidget>(this, CategoryClass))
		{
			Button->OnClicked.AddUObject(this, &UShopScreenWidget::SelectCategory, static_cast<EShopCategory>(Index));
			CategoryList->AddChild(Button);
			CategoryButtons.Add(Button);
		}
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

	RefreshCategory();
}

void UShopScreenWidget::SelectCategory(EShopCategory InCategory)
{
	Category = InCategory;
	ItemScroll->ScrollToStart();
	RefreshCategory();
}

void UShopScreenWidget::RefreshCategory()
{
	int32 Counts[static_cast<int32>(EShopCategory::Count)] = {};

	for (UShopEntryWidget* Entry : Entries)
	{
		const EShopCategory EntryCategory = GetCategory(*Entry->GetItem());
		++Counts[static_cast<int32>(EShopCategory::All)];
		++Counts[static_cast<int32>(EntryCategory)];
		Entry->SetVisibility(Category == EShopCategory::All || Category == EntryCategory ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	for (int32 Index = 0; Index < CategoryButtons.Num(); ++Index)
	{
		const EShopCategory ButtonCategory = static_cast<EShopCategory>(Index);
		CategoryButtons[Index]->SetLabel(FText::Format(LOCTEXT("CategoryCount", "{0} ({1})"), GetShopCategoryText(ButtonCategory), Counts[Index]));
		CategoryButtons[Index]->SetButtonStyle(ButtonCategory == Category ? EStreamButtonStyle::SiteSelected : EStreamButtonStyle::SiteGhost);
		CategoryButtons[Index]->SetVisibility(Counts[Index] > 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	CategoryText->SetText(GetShopCategoryText(Category));
	CountText->SetText(FText::Format(LOCTEXT("ItemCount", "상품 {0}개"), Counts[static_cast<int32>(Category)]));
}

void UShopScreenWidget::HandleChannelChanged(FName ChannelId)
{
	BuildEntries();
}

void UShopScreenWidget::HandleProfileChanged(FName ChannelId)
{
	for (UShopEntryWidget* Entry : Entries)
	{
		Entry->Refresh();
	}
}

void UShopScreenWidget::HandleMoneyChanged(double NewMoney)
{
	MoneyText->SetText(MoneyFormat::Text(NewMoney));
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
		Progress->OnChannelProfileChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
