// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChannelProfileFormWidget.h"
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "Data/ChannelDefinition.h"
#include "Progress/ChannelNames.h"
#include "UI/ChannelIconChoiceWidget.h"
#include "UI/Menu/MenuButtonWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelProfileFormWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelProfileFormWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//저장할 때와 같은 방법으로 다듬은 글의 길이
	int32 GetLength(const UEditableTextBox& Box)
	{
		return ChannelNames::Clean(Box.GetText().ToString(), MAX_int32).Len();
	}

	void SetCount(UThemeTextBlock& Count, int32 Length, int32 MaxLength)
	{
		Count.SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Length, MaxLength)));
		Count.SetColorRole(Length > MaxLength ? EStreamUIColor::BrandText : EStreamUIColor::TextMuted);
	}
}

void UChannelProfileFormWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ConfirmButton->OnClicked.AddUObject(this, &UChannelProfileFormWidget::HandleConfirm);
	ChannelNameBox->OnTextChanged.AddDynamic(this, &UChannelProfileFormWidget::HandleTextChanged);
	ChannelNameBox->OnTextCommitted.AddDynamic(this, &UChannelProfileFormWidget::HandleNameCommitted);
	BroadcastTitleBox->OnTextChanged.AddDynamic(this, &UChannelProfileFormWidget::HandleTextChanged);
	BroadcastTitleBox->OnTextCommitted.AddDynamic(this, &UChannelProfileFormWidget::HandleTitleCommitted);

	if (!ChoiceClass)
	{
		DEBUG_LOG(TEXT("ChoiceClass가 없어 아이콘을 고를 수 없음: %s"), *GetNameSafe(GetClass()));
		return;
	}

	const UStreamUITheme& Theme = *UStreamUITheme::Get();

	for (const FName Picture : Theme.ChannelPictures)
	{
		UChannelIconChoiceWidget* Choice = AddChoice(*PictureList);
		Choice->OnChosen.BindUObject(this, &UChannelProfileFormWidget::ChoosePicture, Picture);
		PictureChoices.Add(Picture, Choice);
	}

	for (const TPair<FName, FLinearColor>& Color : Theme.ChannelIconColors)
	{
		UChannelIconChoiceWidget* Choice = AddChoice(*ColorList);
		Choice->OnChosen.BindUObject(this, &UChannelProfileFormWidget::ChooseColor, Color.Key);
		ColorChoices.Add(Color.Key, Choice);
	}
}

bool UChannelProfileFormWidget::IsTyping() const
{
	return ChannelNameBox->HasKeyboardFocus() || BroadcastTitleBox->HasKeyboardFocus();
}

void UChannelProfileFormWidget::Fill(const UChannelDefinition& Definition, const FChannelState* State)
{
	IconChannelId = Definition.ChannelId;
	ChosenIcon = State ? State->Icon : FChannelIcon();
	ChannelNameBox->SetHintText(ChannelNames::GetDefaultName(Definition));
	ChannelNameBox->SetText(State ? FText::FromString(State->ChannelName) : FText::GetEmpty());
	BroadcastTitleBox->SetHintText(ChannelNames::GetDefaultTitle(Definition));
	BroadcastTitleBox->SetText(State ? FText::FromString(State->BroadcastTitle) : FText::GetEmpty());
	RefreshIcon();
	Refresh();
}

UChannelIconChoiceWidget* UChannelProfileFormWidget::AddChoice(UPanelWidget& List)
{
	UChannelIconChoiceWidget* Choice = CreateWidget<UChannelIconChoiceWidget>(this, ChoiceClass);
	List.AddChild(Choice);
	return Choice;
}

void UChannelProfileFormWidget::ChoosePicture(FName Picture)
{
	ChosenIcon.Picture = Picture;
	RefreshIcon();
	ReturnFocus();
}

void UChannelProfileFormWidget::ChooseColor(FName Color)
{
	ChosenIcon.Color = Color;
	RefreshIcon();
	ReturnFocus();
}

void UChannelProfileFormWidget::ReturnFocus()
{
	if (LastBox)
	{
		LastBox->SetKeyboardFocus();
	}
}

void UChannelProfileFormWidget::RefreshIcon()
{
	const FChannelIcon Icon = UStreamUITheme::Get()->ResolveChannelIcon(IconChannelId, ChosenIcon);
	IconPreview->SetIcon(Icon);

	for (const TPair<FName, TObjectPtr<UChannelIconChoiceWidget>>& Choice : PictureChoices)
	{
		const bool bSelected = Choice.Key == Icon.Picture;
		Choice.Value->Show({ Choice.Key, bSelected ? Icon.Color : FName() }, bSelected);
	}

	for (const TPair<FName, TObjectPtr<UChannelIconChoiceWidget>>& Choice : ColorChoices)
	{
		Choice.Value->Show({ FName(), Choice.Key }, Choice.Key == Icon.Color);
	}
}

void UChannelProfileFormWidget::Refresh()
{
	SetCount(*ChannelNameCount, GetLength(*ChannelNameBox), ChannelNames::MaxNameLength);
	SetCount(*BroadcastTitleCount, GetLength(*BroadcastTitleBox), ChannelNames::MaxTitleLength);
	ConfirmButton->SetIsEnabled(CanConfirm());
}

bool UChannelProfileFormWidget::CanConfirm() const
{
	return GetLength(*ChannelNameBox) <= ChannelNames::MaxNameLength && GetLength(*BroadcastTitleBox) <= ChannelNames::MaxTitleLength;
}

void UChannelProfileFormWidget::HandleConfirm()
{
	if (CanConfirm())
	{
		Confirm();
	}
}

void UChannelProfileFormWidget::HandleTextChanged(const FText& Text)
{
	Refresh();
}

void UChannelProfileFormWidget::HandleNameCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	LastBox = ChannelNameBox;

	if (CommitMethod == ETextCommit::OnEnter)
	{
		BroadcastTitleBox->SetKeyboardFocus();
	}
}

void UChannelProfileFormWidget::HandleTitleCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	LastBox = BroadcastTitleBox;

	if (CommitMethod == ETextCommit::OnEnter)
	{
		HandleTitleEntered();
	}
}
