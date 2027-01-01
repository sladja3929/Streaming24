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

	if (AltButton)
	{
		AltButton->OnClicked.AddUObject(this, &UConfirmDialogWidget::HandleAlt);
		AltButton->SetVisibility(ESlateVisibility::Collapsed);
	}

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

	if (AltButton)
	{
		AltButton->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UConfirmDialogWidget::OpenChoice(const FText& Title, const FText& Body, const FText& ConfirmLabel, FSimpleDelegate InOnConfirmed, const FText& AltLabel, FSimpleDelegate InOnAltConfirmed)
{
	Open(Title, Body, ConfirmLabel, MoveTemp(InOnConfirmed));

	if (AltButton)
	{
		AltButton->SetLabel(AltLabel);
		AltButton->SetVisibility(ESlateVisibility::Visible);
		OnAltConfirmed = MoveTemp(InOnAltConfirmed);
	}
	else
	{
		DEBUG_LOG(TEXT("확인 창에 AltButton이 없어 두 번째 선택을 보이지 않음"));
	}
}

void UConfirmDialogWidget::Close()
{
	bOpen = false;
	OnConfirmed.Unbind();
	OnAltConfirmed.Unbind();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UConfirmDialogWidget::HandleConfirm()
{
	//실행 중에 이 창이나 화면이 없어질 수 있어 먼저 닫음
	const FSimpleDelegate Confirmed = OnConfirmed;
	Close();
	Confirmed.ExecuteIfBound();
}

void UConfirmDialogWidget::HandleAlt()
{
	const FSimpleDelegate Confirmed = OnAltConfirmed;
	Close();
	Confirmed.ExecuteIfBound();
}
