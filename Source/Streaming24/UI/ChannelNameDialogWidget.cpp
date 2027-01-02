// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelNameDialogWidget.h"
#include "Components/EditableTextBox.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelNameDialogWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelNameDialogWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UChannelNameDialogWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	CancelButton->OnClicked.AddUObject(this, &UChannelNameDialogWidget::Close);
	SetVisibility(ESlateVisibility::Collapsed);
}

void UChannelNameDialogWidget::Open(const UChannelDefinition& Definition, const FChannelState* State, const FText& Title, const FText& Body, const FText& ConfirmLabel, bool bCanName, FOnNamed InOnNamed)
{
	TitleText->SetText(Title);
	BodyText->SetText(Body);
	BodyText->SetColorRole(EStreamUIColor::TextMuted);
	ConfirmButton->SetLabel(ConfirmLabel);
	ChannelNameField->SetVisibility(bCanName ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	OnNamed = MoveTemp(InOnNamed);
	bOpen = true;
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Fill(Definition, State);
	LastBox = bCanName ? ChannelNameBox : BroadcastTitleBox;
	ReturnFocus();
}

void UChannelNameDialogWidget::Close()
{
	if (!bOpen)
	{
		return;
	}

	bOpen = false;
	OnNamed.Unbind();
	SetVisibility(ESlateVisibility::Collapsed);
	OnClosed.ExecuteIfBound();
}

bool UChannelNameDialogWidget::CanConfirm() const
{
	return bOpen && Super::CanConfirm();
}

void UChannelNameDialogWidget::Confirm()
{
	//실행 중에 이 창이나 화면이 없어질 수 있어 복사해 둔 것으로 실행하고, 끝난 뒤 남아 있는지 확인
	const FOnNamed Named = OnNamed;
	const TWeakObjectPtr<UChannelNameDialogWidget> Self(this);
	const FText Error = Named.IsBound() ? Named.Execute(ChannelNameBox->GetText().ToString(), BroadcastTitleBox->GetText().ToString(), ChosenIcon) : FText::GetEmpty();

	if (!Self.IsValid())
	{
		return;
	}

	if (Error.IsEmpty())
	{
		Close();
		return;
	}

	//쓴 글을 잃지 않도록 창을 남기고 이유를 보임
	BodyText->SetText(Error);
	BodyText->SetColorRole(EStreamUIColor::BrandText);
}

void UChannelNameDialogWidget::HandleTitleEntered()
{
	HandleConfirm();
}
