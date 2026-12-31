// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Menu/SettingRowWidgets.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "UI/Menu/MenuButtonWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSettingRowWidgets, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSettingRowWidgets, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "SettingRow"

void USettingOptionWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (LabelText)
	{
		LabelText->SetText(Label);
	}
}

void USettingOptionWidget::SetOptions(const TArray<FText>& Labels)
{
	OptionBox->ClearChildren();
	Options.Reset();

	if (!OptionClass)
	{
		DEBUG_LOG(TEXT("OptionClass가 지정되지 않음: %s"), *GetNameSafe(GetClass()));
		return;
	}

	for (const FText& OptionLabel : Labels)
	{
		UMenuButtonWidget* Option = CreateWidget<UMenuButtonWidget>(this, OptionClass);
		Option->SetLabel(OptionLabel);
		Option->OnClicked.AddUObject(this, &USettingOptionWidget::HandleClicked, Options.Num());

		if (UHorizontalBoxSlot* OptionSlot = Cast<UHorizontalBoxSlot>(OptionBox->AddChild(Option)))
		{
			OptionSlot->SetPadding(FMargin(Options.IsEmpty() ? 0.f : 8.f, 0.f, 0.f, 0.f));
		}

		Options.Add(Option);
	}
}

void USettingOptionWidget::SetSelected(int32 Index)
{
	for (int32 OptionIndex = 0; OptionIndex < Options.Num(); ++OptionIndex)
	{
		Options[OptionIndex]->SetButtonStyle(OptionIndex == Index ? EStreamButtonStyle::Selected : EStreamButtonStyle::Secondary);
	}
}

void USettingOptionWidget::SetOptionLabel(int32 Index, const FText& OptionLabel)
{
	if (Options.IsValidIndex(Index))
	{
		Options[Index]->SetLabel(OptionLabel);
	}
}

void USettingOptionWidget::SetOptionEnabled(int32 Index, bool bEnabled)
{
	if (Options.IsValidIndex(Index))
	{
		Options[Index]->SetIsEnabled(bEnabled);
	}
}

void USettingOptionWidget::HandleClicked(int32 Index)
{
	SetSelected(Index);
	OnPicked.ExecuteIfBound(Index);
}

void USettingSliderWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (LabelText)
	{
		LabelText->SetText(Label);
	}
}

void USettingSliderWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Slider->OnValueChanged.AddDynamic(this, &USettingSliderWidget::HandleValueChanged);
}

void USettingSliderWidget::SetRange(float InMin, float InMax)
{
	MinValue = InMin;
	MaxValue = FMath::Max(InMax, InMin + UE_KINDA_SMALL_NUMBER);
}

void USettingSliderWidget::SetDisplay(const FText& Format, float Scale)
{
	DisplayFormat = Format;
	DisplayScale = Scale;
}

void USettingSliderWidget::SetValue(float Value)
{
	const float Clamped = FMath::Clamp(Value, MinValue, MaxValue);
	Slider->SetValue((Clamped - MinValue) / (MaxValue - MinValue));
	Refresh(Clamped);
}

void USettingSliderWidget::Refresh(float Value)
{
	FillBar->SetPercent((Value - MinValue) / (MaxValue - MinValue));
	ValueText->SetText(FText::Format(DisplayFormat.IsEmpty() ? LOCTEXT("Percent", "{0}%") : DisplayFormat, FMath::RoundToInt32(Value * DisplayScale)));
}

void USettingSliderWidget::HandleValueChanged(float Ratio)
{
	const float Value = FMath::Lerp(MinValue, MaxValue, Ratio);
	Refresh(Value);
	OnValueChanged.ExecuteIfBound(Value);
}

#undef LOCTEXT_NAMESPACE
