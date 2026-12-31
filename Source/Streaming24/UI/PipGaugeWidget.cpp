// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipGaugeWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipGaugeWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipGaugeWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UPipGaugeWidget::SetGaugeName(const FText& DisplayName)
{
	NameText->SetText(DisplayName);
}

void UPipGaugeWidget::SetRatio(float Ratio)
{
	RatioBar->SetPercent(Ratio);
	RatioBar->SetFillColorAndOpacity(UStreamUITheme::Get()->GetColor(Ratio < LowRatio ? LowColor : NormalColor));
}
