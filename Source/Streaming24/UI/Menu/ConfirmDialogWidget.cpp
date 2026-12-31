// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/ConfirmDialogWidget.h"
#include "Components/TextBlock.h"
#include "UI/Menu/MenuButtonWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogConfirmDialogWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogConfirmDialogWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UConfirmDialogWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ConfirmButton->OnClicked.AddUObject(this, &UConfirmDialogWidget::HandleConfirm);
	CancelButton->OnClicked.AddUObject(this, &UConfirmDialogWidget::Close);
	SetVisibility(ESlateVisibility::Collapsed);
}

void UConfirmDialogWidget::Open(const FText& Title, const FText& Body, const FText& ConfirmLabel, FSimpleDelegate InOnConfirmed)
{
	TitleText->SetText(Title);
	BodyText->SetText(Body);
	ConfirmButton->SetLabel(ConfirmLabel);
	OnConfirmed = MoveTemp(InOnConfirmed);
	bOpen = true;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UConfirmDialogWidget::Close()
{
	bOpen = false;
	OnConfirmed.Unbind();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UConfirmDialogWidget::HandleConfirm()
{
	//실행 중에 이 창이나 화면이 없어질 수 있어 먼저 닫음
	const FSimpleDelegate Confirmed = OnConfirmed;
	Close();
	Confirmed.ExecuteIfBound();
}
