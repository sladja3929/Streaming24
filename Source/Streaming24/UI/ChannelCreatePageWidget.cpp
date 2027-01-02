// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelCreatePageWidget.h"
#include "Components/EditableTextBox.h"
#include "Data/ChannelDefinition.h"
#include "Engine/World.h"
#include "Progress/ChannelNames.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Shop/ShopItemDefinition.h"
#include "Shop/ShopSubsystem.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelCreatePageWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelCreatePageWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ChannelCreatePage"

namespace
{
	//쓴 글이 없으면 기본 글을 흐리게 보여 줌
	void SetPreview(UThemeTextBlock& TextBlock, const UEditableTextBox& Box, int32 MaxLength, const FText& Default)
	{
		const FString Text = ChannelNames::Clean(Box.GetText().ToString(), MaxLength);
		TextBlock.SetText(Text.IsEmpty() ? Default : FText::FromString(Text));
		TextBlock.SetColorRole(Text.IsEmpty() ? EStreamUIColor::TextMuted : EStreamUIColor::Text);
	}
}

void UChannelCreatePageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	const UWorld* World = GetWorld();
	Progress = World->GetSubsystem<UStreamProgressSubsystem>();
	Shop = World->GetSubsystem<UShopSubsystem>();
}

void UChannelCreatePageWidget::SetChannel(const UChannelDefinition& InDefinition)
{
	if (Definition == &InDefinition)
	{
		return;
	}

	Definition = &InDefinition;
	LastBox = nullptr;
	PageTitleText->SetText(FText::Format(LOCTEXT("PageTitle", "{0} 채널 만들기"), InDefinition.DisplayName));
	Fill(InDefinition, nullptr);
	RefreshAvailability();
}

void UChannelCreatePageWidget::DiscardIfOpened()
{
	if (Definition && Progress->FindChannel(Definition->ChannelId))
	{
		Definition = nullptr;
	}
}

void UChannelCreatePageWidget::RefreshAvailability()
{
	if (!Definition)
	{
		return;
	}

	FText Reason;
	bCanOpen = Shop->HasChannelSet(*Definition);

	if (!bCanOpen)
	{
		const UChannelShopItem* Set = Shop->FindChannelSet(*Definition);
		Reason = Set ? FText::Format(LOCTEXT("SetRequired", "상점에서 {0}|hpp(을,를) 먼저 구매해 주세요"), Set->DisplayName) : LOCTEXT("Unavailable", "아직 개설할 수 없는 채널입니다");
	}

	ReasonText->SetText(Reason);
	ReasonText->SetVisibility(Reason.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Refresh();
}

void UChannelCreatePageWidget::Refresh()
{
	Super::Refresh();

	if (Definition)
	{
		SetPreview(*PreviewNameText, *ChannelNameBox, ChannelNames::MaxNameLength, ChannelNames::GetDefaultName(*Definition));
		SetPreview(*PreviewTitleText, *BroadcastTitleBox, ChannelNames::MaxTitleLength, ChannelNames::GetDefaultTitle(*Definition));
	}
}

bool UChannelCreatePageWidget::CanConfirm() const
{
	return bCanOpen && Definition && Super::CanConfirm();
}

void UChannelCreatePageWidget::Confirm()
{
	//개설 알림을 받은 화면이 이 페이지를 접으므로 쓴 글을 먼저 받아 둠
	const FName ChannelId = Definition->ChannelId;
	const FString Name = ChannelNameBox->GetText().ToString();
	const FString Title = BroadcastTitleBox->GetText().ToString();
	const FChannelIcon Icon = ChosenIcon;

	if (!Progress->OpenChannel(*Definition))
	{
		DEBUG_LOG(TEXT("채널을 개설하지 못함: %s"), *ChannelId.ToString());
		return;
	}

	Progress->NameChannel(ChannelId, Name);
	Progress->SetChannelProfile(ChannelId, Title, Icon);
	Definition = nullptr;
	OnOpened.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE
