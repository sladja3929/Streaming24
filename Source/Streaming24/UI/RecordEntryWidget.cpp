//Fill out your copyright notice in the Description page of Project Settings.

#include "UI/RecordEntryWidget.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Data/RecordDefinition.h"
#include "Engine/Texture2D.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "RecordEntry"

void URecordEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SelectButton->OnClicked.AddDynamic(this, &URecordEntryWidget::HandleClicked);
}

void URecordEntryWidget::SetRecord(const URecordDefinition& InRecord)
{
	Record = &InRecord;
	NameText->SetText(InRecord.DisplayName);
	const FText Fit = InRecord.GetFitText();
	FitText->SetText(Fit.IsEmpty() ? LOCTEXT("AnyTime", "언제나 무난") : FText::Format(LOCTEXT("Fit", "잘 맞는 때: {0}"), Fit));

	if (UTexture2D* Texture = InRecord.JacketTexture)
	{
		//책장의 작은 재킷에 맞춘 낮은 해상도로 보이지 않게 함. 화면이 닫히면 NativeDestruct에서 해제
		Texture->SetForceMipLevelsToBeResident(3600.f);
		FSlateBrush Brush = JacketImage->GetBrush();
		Brush.SetResourceObject(Texture);
		Brush.SetUVRegion(JacketFrontUV);
		JacketImage->SetBrush(Brush);
	}
}

void URecordEntryWidget::Refresh(const FText& Status, bool bSelectable, bool bSelected)
{
	SelectButton->SetIsEnabled(bSelectable);
	JacketImage->SetColorAndOpacity(bSelectable ? FLinearColor::White : EmptyTint);
	SelectedFrame->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	StockText->SetText(Status);
}

void URecordEntryWidget::HandleClicked()
{
	if (Record)
	{
		OnClicked.ExecuteIfBound(*Record);
	}
}

void URecordEntryWidget::NativeDestruct()
{
	if (UTexture2D* Texture = Record ? Record->JacketTexture.Get() : nullptr)
	{
		Texture->SetForceMipLevelsToBeResident(0.f);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
