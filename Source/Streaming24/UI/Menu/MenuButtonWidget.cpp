// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/MenuButtonWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMenuButtonWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMenuButtonWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UMenuButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	Refresh();
}

void UMenuButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Button->OnClicked.AddDynamic(this, &UMenuButtonWidget::HandleClicked);
}

void UMenuButtonWidget::SetLabel(const FText& InLabel)
{
	Label = InLabel;
	Refresh();
}

void UMenuButtonWidget::SetButtonStyle(EStreamButtonStyle InButtonStyle)
{
	ButtonStyle = InButtonStyle;
	Refresh();
}

void UMenuButtonWidget::Refresh()
{
	//디자이너에서는 묶인 위젯이 아직 없을 수 있음
	if (!Button || !Icon || !LabelText)
	{
		return;
	}

	//고른 항목은 바탕이 밝아 글을 어둡게 함
	const EStreamUIColor ContentColor = ButtonStyle == EStreamButtonStyle::Selected ? EStreamUIColor::TextInverse : EStreamUIColor::Text;
	Button->SetButtonStyle(ButtonStyle);
	LabelText->SetText(Label);
	LabelText->SetVisibility(Label.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	LabelText->SetColorRole(ContentColor);
	Icon->SetIcon(IconName);
	Icon->SetVisibility(IconName.IsNone() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Icon->SetColorRole(ContentColor);
}

void UMenuButtonWidget::HandleClicked()
{
	OnClicked.Broadcast();
}
