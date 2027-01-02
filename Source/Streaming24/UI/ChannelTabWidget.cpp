// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelTabWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelTabWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelTabWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "ChannelTab"

void UChannelTabWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Button->OnClicked.AddDynamic(this, &UChannelTabWidget::HandleClicked);
}

void UChannelTabWidget::SetChannel(FName InChannelId)
{
	ChannelId = InChannelId;
	SetSelected(false);
}

void UChannelTabWidget::SetProfile(const FText& DisplayName, const FChannelIcon& ChosenIcon)
{
	NameText->SetText(DisplayName);
	Icon->SetChannelIcon(ChannelId, ChosenIcon);
	Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UChannelTabWidget::SetUnopened(const FText& Kind)
{
	NameText->SetText(LOCTEXT("Unopened", "새 채널"));
	Icon->SetVisibility(ESlateVisibility::Collapsed);
	SetStatus(Kind, EStreamUIColor::TextDisabled);
}

void UChannelTabWidget::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
	Button->SetButtonStyle(bSelected ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	//고른 탭은 바탕이 밝아 글을 어둡게 함
	NameText->SetColorRole(bSelected ? EStreamUIColor::TextInverse : EStreamUIColor::Text);
}

void UChannelTabWidget::SetStatus(const FText& Status, EStreamUIColor ColorRole)
{
	StatusText->SetText(Status);
	StatusText->SetColorRole(bSelected ? EStreamUIColor::TextInverse : ColorRole);
}

void UChannelTabWidget::HandleClicked()
{
	OnClicked.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE
